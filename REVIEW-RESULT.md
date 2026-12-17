# REVIEW-RESULT.md - p25-merge review (read-only; this file is the only one written)

MERGE-WITH-NITS

Independent review of `git diff 8136ddd99080d235aed6b12d7c31070089edbab7..HEAD` (branch
`saguaro/q1-p25-merge`, HEAD `53dddbaf81`; 17 files, +3205/-2) against `PLAN-p25-merge.md` and
`REPORT-p25-merge.md`. The range is four first-parent commits on this line - the two `--no-ff`
merges (`b7b620b18c`, `74d33e9b91`), the adoption (`692fec0ac6`) and the report (`53dddbaf81`) -
plus the two branches' own histories. Every load-bearing claim was re-verified first-hand against
the tree and git history, not from the report's memory. No GPU, no engine, no nvidia-smi; no path
outside the worktree; relative paths only; the three CPU test modules the change turns on were run
one at a time (logs/scratch under `scratch/review/`).

Verdict: **MERGE-WITH-NITS** - no blocking finding, no plan item left undone; one disclosed
housekeeping deviation (N1) and three disclosed observations for the manager.

## What was reviewed, and how

**Merge fidelity (items 1 and 2).** Both merges are real `--no-ff` merges with the expected
parents and merge-base, and both are faithful to the reviewed branch tips:

- `b7b620b18c` (p25-remap-bench): parents `8136ddd990` (base) + `0b014d67b8` (the branch tip),
  merge-base `d252157ace` - a real diverged merge. `git diff b7b620b18c 0b014d67b8` over the
  branch's added paths (`tools/bench/*`, `tools/test_vmm_remap_bench.py`,
  `REPORT-p25-remap-bench.md`, `FIX-REPORT.md`) is empty, and the merge's combined diff
  (`git show --cc`) shows additions only - no both-sides file, so nothing of the base's was
  touched or lost.
- `74d33e9b91` (p3-binding-probe): parents `b7b620b18c` + `8893c9ee48` (the branch tip - the
  pass-13 review whose verdict is MERGE). `runtime/mem/**` in the merge tree is byte-identical to
  the branch tip. For the four both-sides files (`CMakeLists.txt`, `engines/qfn/CMakeLists.txt`,
  `engines/qfn/metal/CMakeLists.txt`, `engines/qfn/src/program/generate.cpp`) the merge's delta
  over its first parent (`git diff b7b620b18c 74d33e9b91`) is patch-identical to p3's own delta
  (`git diff edc1808e66 8893c9ee48`) - verified by diffing the two patches (IDENTICAL), so p3's
  hunks landed whole and int-14b's line contributed nothing extra or lost. The `REVIEW-RESULT.md`
  + `FIX-REPORT.md` add/add conflicts were resolved keeping this line's artifacts (they do not
  appear in the merge's `--cc`, i.e. the result equals first-parent); p3's branch copies stay
  reachable in the second-parent history. Disclosed in the report and reasonable (house precedent
  `465a52d875`); the FIX-REPORT kept is p25-remap-bench's, p3's fix rounds remain in history.

**The adoption (`692fec0ac6`, item 3).** Confined to `tools/bench/` (the benchmark, its README,
and its CPU source-contract test) - it touches no engine source. Verified first-hand:

- *Step 1 is the shared core.* `tools/bench/vmm_remap_bench.cu:1204` calls
  `saguaro::mem::binding_selftest_map_checksum_unmap(dev, SELFTEST_ITERS, &done, why)`; the
  signature matches `runtime/mem/include/saguaro/mem/binding_selftest_core.hpp:110`
  `(int, int, int*, std::string&)`. The core's device pin (`binding_selftest_core.hpp:116-137`,
  a `DeviceGuard` that restores the previous device on every exit) and its pin fail-fast
  (`:123-137`, a pin that cannot be taken returns false before any cycle) are inherited - the
  bench's own `cudaSetDevice(dev)` at `vmm_remap_bench.cu:1187` is a no-op for the core (cur==dev,
  guard not held), so there is no pin conflict. The old hand-rolled 10-iteration loop is gone; the
  only loop now lives once, in the shared header.
- *Step 2 keeps the richer on-card steps AROUND the core, not a second copy.*
  `vmm_remap_bench.cu:1210-1321`: the captured graph (`partial_k` + ordered `reduce_k`, the
  kernel-side checksum; `fill_k` runs outside the graph, as in the items) is replayed across a
  remap of the configurable `--selftest-n` window - set A filled once while mapped, set B created
  + filled, then replay 1 over set A and replay 2 over the fresh set B under the same VA with the
  SAME graph exec, the kernel-side checksum matching bitwise (`:1294`, `:1311`). This is item 3's
  on-card property at the self-test's size. The N2 discipline (create-refused releases its handles
  + the reservation) is carried: set A's create-refused early-returns after releasing
  (`:1232-1237`); set B's create-refused falls through to the single cleanup at `:1322-1329`.
- *No leak / no double-free on any path.* Traced every exit: the `q.ok`-false (`:1194`),
  reserve-false (`:1223`) and set-A-create-false (`:1236`) returns all precede the stream/graph
  allocations or release what they took; after graph capture there is no early return, so the one
  cleanup (`:1322-1329`) always runs and frees `ha`/`hb`/`win`/`exec`/`s`/`partials`/`sum`/
  `sum_host` exactly once. The zero-filled tail handles on a set-B create failure are safe because
  `vmm_release` guards the null (`vmm_remap_bench.cu:232` CUDA, `:299` HIP: `return h ? ... : 0`),
  and `st_unbind` (`:1176`) unmaps only what was mapped (refused unmaps return an ignored error).
- *The builds carry the core.* README + source-header commands add `-Iengines/qfn/include
  -Iruntime/mem/include` and `engines/qfn/src/core/vmm.cpp` (mortar's also `-DSAGUARO_USE_HIP=1`
  and `-Iinclude/maya/hip_compat`). The core's symbols are all declared in
  `engines/qfn/include/strata/core/vmm.hpp` (`vmm_available:34`, `vmm_granularity:40`,
  `vmm_chunk_free:43`, `vmm_last_error:47`, `VmmRange::{reserve,release,base,map_range,unmap,
  set_va_tag}`) and defined in `vmm.cpp` across its CUDA (`:130-245`), HIP (`:341-446`) and no-VMM
  (`:461-473`) branches. The include roots match what the engine itself gives `vmm.cpp`
  (`engines/qfn/CMakeLists.txt:41` adds `runtime/mem/include`; `strata_engine`'s PUBLIC include is
  `engines/qfn/include`, `:1002`), and `vmm.cpp`'s header closure stays in-root
  (`mem_route.hpp` -> `saguaro/mem/{backend,ledger}.hpp` under `runtime/mem/include`, which reach
  only stdlib + `types.hpp`). The bench's own `vmm_*` wrappers are `static` and in the global
  namespace, so they do not collide with the core's `strata::core::*`.
- *The test re-pin is plan-mandated and stronger, not weakened.* The one changed pin,
  `test_the_self_test_is_the_ten_iteration_shape` -> `test_the_self_test_adopted_the_shared_core`
  (`tools/test_vmm_remap_bench.py:132-144`), drops the obsolete `it <= SELFTEST_ITERS` loop pin
  (the plan requires that loop gone) and pins the adopted shape instead: the core include (`:137`),
  the core call (`:138`), `SELFTEST_ITERS` still used (`:139`), the old pin's three step names kept
  plus `--selftest-n` (`:141`), and the old fused loop's print absent (`:144`). That is 8 assertions
  against the old 4 - strictly stronger, and it pins exactly the shape the plan now requires. No
  other test was touched; a new README build-flags pin (`:191-199`) and one source-header line
  (`:216`) were added. Nothing went answered -> refused/fails; the module is 23/23 OK.

## Code review - the brief's checklist

- **Correctness bugs:** none found. The adoption's logic, cleanup and symbol/include closure are
  sound (above). The only unverified surface is the first real nvcc/hipcc compile of
  `binding_selftest_core.hpp` + `vmm.cpp` under the bench's build command - no toolkit on this
  CPU-only box; disclosed as the report's GPU item 2 / O3, and it is manager card work, not a code
  defect.
- **Feature-OFF behaviour unchanged (byte-identical paths):** the adoption changes only
  `tools/bench/`, which is not a CMake target anywhere (`grep -rn vmm_remap_bench
  --include=CMakeLists.txt` is empty) - it is built and run by hand per the README on the card
  hosts. The engine is untouched by the adoption, so it is byte-identical to the p3-merged state,
  which the pass-13 review already graded feature-OFF-unchanged (the binding probe is dormant - the
  verdict table ships Unknown everywhere, `binding_selftest.cpp`'s self-test never runs, nothing
  remaps). The merge brought in exactly the reviewed p3 changes (patch-identical, above), so no
  unreviewed engine behaviour entered this line.
- **Locks / threads / stdout interleaving:** the adoption adds no lock, no `std::thread`, no
  atomic (the `<atomic>` include and the `-pthread` flags in the diff are pre-existing context /
  build-command text, not new). The bench self-test is single-threaded (one stream, sequential
  launches, `std::printf`); the core prints nothing (it returns `bool` + `why`), so step 1 cannot
  interleave with step 2's prints. The core's `vmm_available`/`vmm_granularity` reach the engine's
  pre-existing `std::call_once`-cached device query (`vmm.cpp`) - no nested acquire of a
  non-reentrant lock is introduced. The engine's load path (generate.cpp's per-device
  `binding_probe` line, to stderr) is the reviewed p3 behaviour, unchanged here.
- **Generated file:** `serve/qfn_engine.py`, `engines/qfn/serve/server.py` and
  `tools/saguaro/extract_qfn_engine.py` are a 0-line diff over the range (verified) - the
  generator route holds; nothing was hand-edited. (`engines/qfn/src/program/generate.cpp` is a
  source file, not that generated artifact; its change is the reviewed p3 `binding_probe` line.)
- **Tests really exercise the change:** the adoption's shape is pinned by
  `tools/test_vmm_remap_bench.py` (23/23 OK, re-run here) and the shared core it now calls is
  exercised on CPU by `gpu_fake_binding_selftest_test` (10/10 on gpu::fake, unpinnable device fails
  fast, probe -> pointer_table, verdict Unknown - re-run here, rc 0) and `mem_binding_test` (79
  checks OK - re-run here, rc 0). The bench's `selftest()` itself is GPU code with no CPU harness -
  as on the p25 branch - so its on-card run is manager GPU work (below); the CPU-verifiable half
  (the contract + the core) is covered.
- **No paths outside the repo, no secrets:** the three changed files carry no absolute out-of-repo
  code path and no secret. The only `/tmp` hits are `README.md:35,40`'s `/tmp/gpu-status` CLAIM
  line - documentation of the card hosts' run protocol, pinned by `test_the_host_rules_are_carried`
  (`test_vmm_remap_bench.py:207`) - not a path the build or a test reads or writes.
- **No attribution lines:** `git log` over the range has no `Co-Authored-By` / `Claude-Session` /
  `Assisted-by` / generated-with trailer (grep empty).

## Findings by severity

**Blocking (FIX-FIRST):** none. No correctness defect, no plan item left undone, no test weakened
or turned answered -> refused/fails.

**Nits:**

- **N1 - the report is committed where the plan said "untracked" (disclosed; manager's call).**
  `PLAN-p25-merge.md:8` ends "REPORT-p25-merge.md untracked"; the report is instead committed
  (`53dddbaf81`, force-added past the shared `info/exclude` that names `REPORT-*.md`). The report
  discloses this as its O1: the run's instructions said to commit it, the instructions governed, and
  `git rm --cached` is offered if the manager wants it untracked. This is a tracking-state
  deviation, not missing or deferred work - the report is written - and committing review/fix
  artifacts is the house way (`REPORT-int-14b.md`, the p3 branch's `REVIEW-RESULT.md`/`FIX-REPORT.md`
  are all committed). Flagged so the manager confirms which governs; it touches no code.

**Observations (disclosed by the coder; not findings against the code):**

- **O-a - step 2's shape is a judgment call (report O2).** The plan lists "configurable n" among
  the richer steps to keep; in the adoption `--selftest-n` sizes step 2's window only, while step 1's
  core cycles its fixed `kChunks = 4` (`binding_selftest_core.hpp:147`). Making the core take `n`
  would mean editing the shared core (which the engine's load probe also runs) - out of this job's
  scope - so keeping `n` as step 2's window is the conservative reading. The plan's "richer steps
  around the core" is met (captured-graph replay, kernel-side checksum, configurable n all present
  as step 2).
- **O-b - the first real card compile is unverified here (report GPU item 2 / O3).** The include
  closure and symbol definitions are verified in-root (above), but `binding_selftest_core.hpp` +
  `vmm.cpp` have never been through nvcc/hipcc on this box; the mortar HIP path additionally needs
  ROCm >= 6 for `vmm.cpp`'s HIP branch (older ROCm compiles the no-VMM stubs and the self-test then
  fails fast with a naming reason rather than faulting, `vmm.cpp:461-473`). This is manager card
  work, listed below.
- **O-c - the conflict resolution keeps this line's artifacts (report item 2).** Disclosed and
  reasonable (house precedent `465a52d875`); p3's branch-tip `REVIEW-RESULT.md` / `FIX-REPORT.md`
  remain reachable in the merge's second-parent history. No action owed.

## Plan conformance

`PLAN-p25-merge.md` is the binding text (Ken 12-15). It names "p3-binding-probe's PLAN-UPDATE-2"
as the adoption's source; that file is not tracked in this lineage (`git log --all` for it is
empty, as for `ref/SPEC-saguaro.md`), and the plan carries the adoption's substance inline, so the
adoption is graded against the plan's own text. Every item:

| # | Plan item (PLAN-p25-merge.md) | State | Commit / evidence |
|---|---|---|---|
| 1 | Merge `saguaro/q1-p25-remap-bench` (passed review; built on rel-1310) | done | `b7b620b18c` - real `--no-ff` (base `8136ddd990` + tip `0b014d67b8`, merge-base `d252157ace`); merge tree == branch tip on the added paths; no both-sides file (`--cc` shows additions only) |
| 2 | Merge `saguaro/q1-p3-binding-probe` (passed, pass 13 `8893c9ee48`, MERGE) | done | `74d33e9b91` - real `--no-ff` (`b7b620b18c` + tip `8893c9ee48`); `runtime/mem/**` == branch tip; both-sides delta patch-identical to p3's (`edc1808e66..8893c9ee48`); REVIEW-RESULT/FIX-REPORT add/add kept this line's, p3's in 2nd-parent history, disclosed |
| 3a | bench `selftest()` calls `binding_selftest_map_checksum_unmap()` (core ~110) for the map/checksum/unmap core, inheriting device pin + pin fail-fast | done | `692fec0ac6` - `vmm_remap_bench.cu:1204` step 1; core pin/fail-fast `binding_selftest_core.hpp:116-137`; signature matches `:110`; no pin conflict with the bench's own `:1187` |
| 3b | richer on-card steps (captured-graph replay, kernel-side checksum, configurable n) kept as extra steps AROUND the core, not a second copy | done | `692fec0ac6` - step 2 `vmm_remap_bench.cu:1210-1321` (graph `partial_k`+`reduce_k`, kernel-side checksum, `--selftest-n`); old hand-rolled loop gone, its print pinned absent (`test_vmm_remap_bench.py:144`); the loop lives once, in the header |
| 3c | CPU build + unit tests only (the card runs CB0 are the manager's) | done | coder ran the CPU build + unit tests and owed the GPU to the manager (disclosed); this review re-ran the three CPU modules the change turns on and confirmed the build current (ninja "no work to do") |
| 4 | `REPORT-p25-merge.md` untracked | done (report written) - tracking deviates, see N1 | report committed `53dddbaf81`; plan said untracked, the coder's run instructions said commit - committed + disclosed (report O1), `git rm --cached` offered; a tracking-state nit, not undone work; manager's call |

No item is left undone; the one deviation (item 4's tracking state) is disclosed, reversible and
touches no code, so it is a nit (N1), not a fix-first. Per the brief, no test was changed from
answered to refused/fails and no assertion was weakened (the re-pin is plan-mandated and stronger).

## Tests re-run by this review (all CPU, one at a time)

Environment `/opt/llm/saguaro/.venv/bin/python`, `TMPDIR=$PWD/scratch` (absolute),
`CUDA_VISIBLE_DEVICES=` empty. No GPU, no engine, no nvidia-smi; no CUDA/HIP test binary run.

- `ninja -C scratch/build -n mem_binding_test gpu_fake_binding_selftest_test`: "no work to do" -
  the tree's CPU test binaries are current with HEAD.
- `tools/test_vmm_remap_bench.py`: **23/23 OK** (the adoption's source contract, incl. the re-pin
  `test_the_self_test_adopted_the_shared_core` and the new `test_the_builds_carry_the_shared_core`).
- `gpu_fake_binding_selftest_test`: **ok** - self-test 10/10 on gpu::fake, unpinnable device fails
  fast, probe -> pointer_table, verdict Unknown; rc 0.
- `mem_binding_test`: **79 checks OK**; rc 0.

I did not re-run the full 89-test ctest or the full 187-target build (the report's claims): the two
binding tests are the only delta over int-14b's 87, both re-run here and passing, the build is
current, and the adoption touches no CMake target. int-14b's serve/tools results stand for the base
(the Python files are byte-identical over the range - the 0-line diff above; report O4).

## GPU work owed to the manager (none run here)

1. The merged tree's full CUDA + HIP builds (int-14b's owed list stands; the p3 merge adds
   `binding_selftest.cpp` to `strata_engine` + `strata_metal_host` and the Metal link fix).
2. The bench's card builds with the adopted commands (README's table: mangonel nvcc sm_75 + the 12.x
   sm_61 build, mortar hipcc gfx1201) - the first real compile of `binding_selftest_core.hpp` +
   `vmm.cpp` under nvcc/hipcc (O-b above); verified here only as far as the in-root include closure
   and the host-half shape go.
3. CB0's card runs, now including `--selftest` on each backend (step 1's core over the engine's
   VmmRange + step 2's graph replay across the remap) feeding REPORT-vmm-remap.md.
4. The on-card load-line smoke (generate.cpp's per-device `binding_probe` stderr line) and the
   multi-device pin/fail-fast check once the verdicts land.
5. After CB0's verdicts: the `kRemapVerdictTable` fill + the `binding_selftest_fake_test.cpp` pin
   update in the same commit (p3 review O2) - not this job.

Rules checked: none touched - SPEC-saguaro.md is absent from this worktree (`ref/` never existed in
this lineage: `git log --all -- ref/SPEC-saguaro.md` empty), and the adoption changes no SPEC rule
surface (`tools/bench/` is a standalone GPU benchmark + its README + its CPU source-contract test,
not the engine's runtime); the rule references in the changed text - ARCH 5.5, section 20, ARCH 20
item 3, D-025, Q11 - are ARCH/BREAKDOWN/DECISIONS entries, not SPEC ids (house precedent, the p3
pass-13 review), and the bench README's PERF-6/PERF-7 are card-host run rules left to the manager,
untouched by the adoption. This review passes `tools/review_lint.py`: OK.

Process: REVIEW-RESULT.md is the only file written; no code edited; no GPU, no engine, no
nvidia-smi; no path outside the worktree read or listed; relative paths only; no `cd ..`, no
`git stash`, no `pkill -f`/`pgrep -f`; no sub-agents; no questions asked; the test modules run one
at a time; `serve/qfn_engine.py` untouched (0-line diff, no generator route needed); `git add`
named-path only, never `-A`; no attribution lines.