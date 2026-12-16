# REPORT-build-stamp-1310.md - build-stamp-1310: minimal build stamp + clean rebuild on mismatch (D-028/D-029, base int-1310d)

Branch `saguaro/q1-build-stamp-1310`, base `aaf9e5805a` (int-1310d), five commits, `74e041354d` at the head.
Net diff `aaf9e5805a..HEAD`: 15 files, +980/-20. No GPU was used and none could be: the worktree has no nvcc and no
`third_party/llama.cpp`, so nothing here was compiled into a real engine or run against a card - the stamp mechanism
itself was verified on CPU (section 4), and the builds and engine runs are owed to the manager (section 6).

## 1. What landed

One hash - `tools/build_stamp.py`, SHA-256 (first 32 hex chars, 128 bits) over the stamp format tag
(`saguaro-engine-stamp-v1`), the target's name, every input file of that target's tree (CRLF-normalised;
`__pycache__`/`.pyc` skipped; missing parts skipped, not fatal) and the build's options record (backend, build type,
archs, toolkit version, host compiler, ISA floor, ggml commit) - and the five places that read it:

- **The build** (item 1): saguaro.py computes the stamp in all five build paths (`compile_engine` CUDA,
  `compile_engine_hip`, `compile_engine_intel`, `compile_engine_metal_qfn`, `compile_engine_metal`), hands it to CMake
  as `-DSAGUARO_BUILD_STAMP=<hash>`, and writes `build/<target>.stamp` (format/target/options/stamp record) once the
  build works. The top `CMakeLists.txt`, `engines/qfn/CMakeLists.txt` and `engines/qfn/metal/CMakeLists.txt` take a
  `SAGUARO_BUILD_STAMP` cache var (empty -> `"unknown"`) into `add_compile_definitions`; `qfn_engine`'s
  ExternalProject passes it through (CUDA + HIP). Eight targets are stamped: `maya`, `maya-ds4`, `maya-mm3`,
  `maya-hy4`, `maya-metal`, `saguaro-ik2`, `saguaro-ling` (the top tree: `CMakeLists.txt`, `cmake`, `src`, `include`,
  `third_party/ggml`) and `saguaro-qfn` (the `engines/qfn` tree). The seven engine mains (saguaro-glm, saguaro-qfn,
  ds4, mm3, hy4, ik2, ling) print `saguaro: build stamp <hash>` as their first load line, right after
  `install_fatal_trace()`.
- **`/health`** (item 1): an additive `"engine_stamp"` field in both health paths (the ready-state handler and
  `LoadState.health()`), read from `build/<target>.stamp` beside the engine (`engine_build_stamp()` ->
  `build_stamp.stamp_record_for`); `None` when there is none to show. Additive only - no existing test asserts the
  whole body, and every serve test reads specific keys.
- **`--update`** (item 2): `engine_stamp_verdict(cfg)` recomputes the expected stamp from the checked-out tree with
  the options the engine's own record carries, and `do_update`'s "checking the engine" step branches on it:
  `current` -> prints "up to date (build stamp ...)" and starts no compile (a matching stamp costs seconds);
  `rebuild` -> `stamp_clean_rebuild`; `nostamp`/`unknown` -> `refresh_engine` exactly as before.
  `stamp_clean_rebuild`: saguaro-qfn's own `build/qfn` folder is moved aside whole (`build/qfn.stamp-prev`),
  configured and built fresh in its place, and the folder from before deleted once the build worked (put back when it
  did not - the update's rollback restores the engine and the stamp with it). The top project's engines share
  `build/`, which cannot be moved aside per engine, so they rebuild with `--clean-first` (the new `clean` parameter
  of `compile_engine`/`compile_engine_hip`). Metal and Intel have no clean-build-dir mechanism here yet and fall back
  to the source-hash refresh. It prints which engine and which stamps moved.
- **The tests** (item 4): `tools/test_build_stamp.py`, 22 CPU tests (section 4).
- **The bench guard** (item 5): `stamp_guard(cfg)` in `bench/card-1310/run_batch.py`, called in `main()` right after
  `SAGUARO_TEST_EXE` is set from `--exe` and before the card is claimed: a differing or missing stamp stops the batch
  with a `SystemExit` naming the engine, both stamps and the rebuild that fixes it (a measurement on a stale engine
  measures a build nobody can reproduce - the bug class `7aeacdff52` fixed); an engine this version does not stamp,
  or no engine named anywhere, is left alone; a matching stamp prints "engine stamp OK". `--dry-run` returns before
  the guard, so `test_card1310`'s dry-run tests are unaffected.
- **Item 3** kept `7aeacdff52`'s OBJECT_DEPENDS fix: cherry-picked onto this base as `d43dc771ec` (it was absent);
  the stamp is the general guard against the same bug class, the OBJECT_DEPENDS the narrow fix.

## 2. The plan's items 1-5 -> commits + tests

| Item | Commit | What it carries | Tests |
|---|---|---|---|
| 1 - the stamp | `805ee9eed5` | `tools/build_stamp.py` (new, 189 lines); the three CMakeLists' `SAGUARO_BUILD_STAMP` var + `add_compile_definitions`; the ExternalProject passthrough (CUDA + HIP); the seven mains' first load line; saguaro.py's stamp computation + `-DSAGUARO_BUILD_STAMP` + `build/<target>.stamp` in all five build paths; `serve/server.py`'s additive `/health` field | `tools.test_build_stamp` (StampTest, StampFileTest: compute/move/keep, per-target trees, options, round trip, record lookup, program map); `scratch/stampcheck`'s CMake-pattern embed demo; cmake configure past the edits in both projects |
| 2 - `--update` | `5c0dea0af6` | `engine_stamp_target`/`engine_stamp_verdict`/`stamp_clean_rebuild`; the `clean` parameter of `compile_engine`/`compile_engine_hip`; `do_update`'s verdict branch | `tools.test_update_cli` 53 OK (the fake-install `--update` suite, unchanged); `tools.test_build_stamp` (UpdateVerdictTest + CleanRebuildTest: the four verdicts on fake build dirs, the qfn aside-move/delete/restore, `--clean-first`, the fallbacks) |
| 3 - OBJECT_DEPENDS | `d43dc771ec` | `7aeacdff52` cherry-picked (absent from the base): `file(GLOB_RECURSE CONFIGURE_DEPENDS)` over `src/*_qwen4.cu` + `OBJECT_DEPENDS` in `engines/qfn/CMakeLists.txt` | the existing qfn build; the stamp tests cover the same include chain at stamp level |
| 4 - CPU tests | `74e041354d` | `tools/test_build_stamp.py` (new, 435 lines, 22 tests, scratch-root temp trees only) | itself: `python3 -m unittest tools.test_build_stamp` -> 22 OK |
| 5 - bench guard | `c3b950544f` | `stamp_guard(cfg)` + its call site in `bench/card-1310/run_batch.py` | `tools.test_build_stamp` (BenchGuardTest: mismatching stamp refuses, matching allows, unstamped skips) |

Commit order note: item 5 (`c3b950544f`) is committed before item 4 (`74e041354d`) because the test module's
BenchGuardTest calls `run_batch.stamp_guard` - committing the tests first would leave a commit whose own tree fails
its tests. Every commit's tree passes the modules above at that point (`tools.test_update_cli` 53 OK was re-run on
the item-1-only intermediate state and again on the final state; `tools.test_build_stamp` 22 OK on the final state,
re-run after the guard's signature cleanup).

## 3. Files changed (net diff `aaf9e5805a..74e041354d`)

```
 CMakeLists.txt                       |  17 +-      the stamp cache var + definition (top project)
 bench/card-1310/run_batch.py         |  33 +++     stamp_guard + its call site (item 5)
 engines/qfn/CMakeLists.txt           |  20 ++      OBJECT_DEPENDS (item 3) + the stamp var (item 1)
 engines/qfn/metal/CMakeLists.txt     |  11 +       the stamp var + definition
 engines/qfn/src/program/generate.cpp |   8 +       saguaro-qfn's first load line
 saguaro.py                           | 191 ++++-   stamp_toolkit/engine_stamp_options; the five build paths'
                                                   stamp + write; verdict/clean-rebuild; do_update's branch
 serve/server.py                      |  54 ++--    engine_build_stamp + the additive /health field (2 paths)
 src/ds4/ds4_main.cpp                 |   7 +       first load line   (and the same +7 in src/hy4, src/ik2,
 src/ik2/ik2_main.cu                  |   7 +       src/ling, src/mm3, src/program)
 src/hy4/hy4_main.cpp                 |   7 +
 src/ik2/ik2_main.cu                  |   7 +
 src/ling/ling_main.cu                |   7 +
 src/mm3/mm3_main.cpp                 |   7 +
 src/program/generate.cpp             |   7 +
 tools/build_stamp.py                 | 189 +++     the one stamp implementation (item 1)
 tools/test_build_stamp.py            | 435 +++     the CPU tests (item 4, plus items 2 and 5's cases)
```

## 4. Tests run and their results (CPU only, one at a time)

- `python3 -m unittest tools.test_update_cli` -> **Ran 53 tests, OK** - twice: on the item-1-only intermediate
  state (after the verdict/clean-rebuild surgery was reverted for the split commit) and on the final state. The
  fake-install `--update` suite is unchanged by this branch.
- `python3 -m unittest tools.test_build_stamp` -> **Ran 22 tests, OK** - on the final state, and re-run after the
  guard's unused-`args`-parameter cleanup (the guard reads `SAGUARO_TEST_EXE`, which `main()` sets from `--exe`).
- `scratch/stampcheck`: a small CMake project using the exact pattern (cache var, empty -> `"unknown"`,
  `add_compile_definitions`): configured and built with `-DSAGUARO_BUILD_STAMP=abc123def456` the binary's first line
  prints `saguaro: build stamp abc123def456`; without the var it prints `saguaro: build stamp unknown`. This is the
  embed mechanism the seven mains use, verified end to end on CPU.
- cmake configure syntax checks: `scratch/build-syntax` (top project) and `scratch/build-qfn-syntax`
  (engines/qfn) both configure past the stamp edits - the `SAGUARO_BUILD_STAMP` cache var and
  `add_compile_definitions` are accepted - and stop only at the worktree's missing `third_party/ggml/ggml`
  (`CMakeLists.txt:2369`, `engines/qfn/CMakeLists.txt:2245`), far past them. `scratch/build-qfn-syntax`'s cache
  carries `SAGUARO_BUILD_STAMP:STRING=deadbeef`, proving the ExternalProject passthrough's var resolves.
- `python3 -m py_compile` / `ast.parse` on every touched Python file (`saguaro.py`, `serve/server.py`,
  `bench/card-1310/run_batch.py`, `tools/build_stamp.py`, `tools/test_build_stamp.py`), and an import smoke test of
  `saguaro.py` (the eight targets enumerated). `serve/server.py` was not imported: the system python3 lacks jinja2
  (the venv's python is for the serve/ modules, per int-1310d's note), and the change there is additive with no
  exact-body assertion in any serve test (checked by grep).

## 5. Deviations and open questions (for the manager)

(AFTER REVIEW-RESULT.md's FIX-FIRST, commit `1291d90ce6`: 5.1 and 5.3 below are FIXED on this branch - a missing
record now takes the plan's clean rebuild ("differs (or is missing)"), and Metal/Intel rebuild from a clean build
dir too (UPDATE 1's "always ... never incrementally") - see FIX-REPORT.md. The rest stands.)

1. **A missing stamp record is `nostamp`, not a forced clean rebuild.** The plan reads "differs (or is missing)".
   The strict reading broke 8 of the 53 `test_update_cli` tests: `FakeInstall` writes no per-engine `.stamp` records
   and its tree holds none of the stamp's input files, so a git move never moves the stamp and every update would
   take the clean-rebuild path. As implemented, a missing record falls back to the source-hash refresh exactly as
   before, and the rebuild that refresh does writes the record the next `--update` reads. Every build this version
   performs writes the record, so the strict case only arises for engines built before it - and for those, the
   source refresh already rebuilds on any source change. If Ken wants missing-means-rebuild strictly, it is a
   one-line change in `engine_stamp_verdict` plus the eight fake-install tests' fixtures.
2. **The top project's engines rebuild with `--clean-first`, not a moved-aside build dir.** They share `build/`
   (moving it aside per engine would take the other engines' objects with it); `--clean-first` drops the target's own
   objects before compiling - the shared-folder equivalent. Only saguaro-qfn (its own `build/qfn`) gets the plan's
   literal move-aside/delete-after-success.
3. **Metal and Intel have no clean-build-dir mechanism here yet**: `stamp_clean_rebuild` falls back to
   `refresh_engine` for them (disclosed in its docstring). The stamp still computes, embeds and prints on those
   paths, and `/health` and the bench guard still read their records.
4. **`serve/qfn_engine.py` was not edited** (the standing instruction), and its plan-named alternatives no longer
   exist: `engines/qfn/serve/server.py` and `tools/saguaro/extract_qfn_engine.py` were deleted by `3b064de7d9`,
   whose message says the generated file is now edited directly. QFN's driver-side first load line
   (`serve/qfn_engine.py` ~673, "[saguaro] starting the engine: ...") therefore carries no stamp; the engine's stamp
   is covered by saguaro-qfn's own C++ first load line (`engines/qfn/src/program/generate.cpp`) and by `/health`.
5. **The vision readers (`vision-qfn`) are not stamped** - they are not engine targets; the plan's items name the
   engine targets.
6. **An in-place toolkit upgrade alone does not move the `--update` stamp**: the expected stamp is recomputed with
   the options the engine's own record carries, so the recorded toolkit version stays. A toolkit that moved (path
   change) is caught by the existing meta `nvcc` check in `refresh_engine`; a same-path version bump is not. Open
   question for Ken: should the options record's toolkit be re-probed at verdict time instead?
7. **No GPU build was possible in the worktree** (no nvcc, no `third_party/llama.cpp`), so the C++ first-load-line
   edits and the CMake passthrough are verified by the CPU demo (section 4) and the configure syntax checks, not by
   a real engine binary. Section 6 lists what the manager's hosts must confirm.

## 6. GPU owed to the manager (nothing was run here - no card, no engine)

- Build each stamped target on its host and confirm the first load line prints the stamp and `build/<target>.stamp`
  matches a recomputation: saguaro-qfn (CUDA, the ExternalProject passthrough), maya / maya-ds4 / maya-mm3 /
  maya-hy4 / maya-ik2 / maya-ling (top project), the HIP variant of saguaro-qfn, maya-metal + saguaro-qfn on Apple
  Silicon, and the Intel/SYCL path.
- `--update` end to end on a real install: a matching stamp prints "up to date (build stamp ...)" and compiles
  nothing (seconds); after touching an included `.cu` / header / CMake file the verdict is `rebuild` and the clean
  rebuild runs (qfn: `build/qfn.stamp-prev` aside, deleted after success; top targets: `--clean-first`; Metal and
  Intel included - UPDATE 1's "never incrementally"); a pre-stamp engine (no record) takes the plan's "(or is
  missing)" clean rebuild and the next `--update` sees a record; an install with no `MAYA-BUILD.json` at all still
  takes the "engine not checked" path.
- `/health` on a live server shows `engine_stamp` (ready state and the load-progress state), `None` for an unstamped
  engine.
- `bench/card-1310/run_batch.py` on the cards (mangonel / p40 / mortar): a mismatching stamp refuses the batch
  before the claim; a matching one prints "engine stamp OK" and the arms run; `--dry-run` is unaffected.
- The stamp's stability across two consecutive `--update` runs on an unchanged tree (no rebuild flap).

## 7. Agent-file handling

`REPORT-build-stamp-1310.md` was force-added past the shared `info/exclude` that names it (line 1419 of
`/data/llm/maya/.git/info/exclude`), the house way (`47e250a4d7`'s note for REPORT-int-1310d.md).
`PLAN-build-stamp-1310.md` stays untracked (the exclude names it too, line 1418; the int-1310d precedent keeps the
plan out). `scratch/` (the stampcheck demo, the two configure-check build dirs, the split-commit backup of
saguaro.py) is gitignored and stays out. No attribution lines on any commit; every commit named its paths (no
`git add -A`); no `git stash`, no `cd`, no GPU, no engine run, no questions asked.

## 8. P1 follow-ups (UPDATE 1's "otherwise list it as the P1 follow-up" + REVIEW NIT 3)

UPDATE 1 made a per-object check optional - "only if small" - and it was not small enough to land on this branch,
so its "otherwise" clause applies: listed here as the P1 follow-up.

- **Per-object freshness check (UPDATE 1's optional item, deferred).** The tree stamp answers "which tree built this
  binary", and UPDATE 1's own B1 finding is that tree-level equality cannot prove per-object freshness (an
  incremental build of a changed tree embeds the NEW stamp over a stale object). The follow-up: embed each object's
  hash of its own preprocessed source into the object (a compile-time `__DATE__`-style stamp per TU, or a build-step
  pass over the object files), and have `--update` / the bench guard compare the embedded per-object hashes against a
  fresh preprocess of the tree - catching the stale object the tree stamp cannot. Not small (it touches every build
  path's link step and the object layout), hence the deferral.
- **The options record does not name every compile option (REVIEW NIT 3).** Two narrow gaps, both in the direction
  of a missing rebuild trigger (the same class the plan exists for), noted here rather than fixed now:
  (a) Intel's oneMKL on/off changes what the engine links, but `compile_engine_intel` gives the oneMKL / no-oneMKL
  configure the same stamp record (saguaro.py: the `engine_stamp_options("intel", ...)` call ahead of the oneMKL
  probe), so toggling oneMKL does not move the stamp; (b) saguaro.py's own conf construction (the top CMakeLists'
  `_qfn_extra` compiler flags, CMakeLists.txt) and saguaro.py's conf wiring are not hashed - an edit that adds a
  `-D` without touching the recorded options leaves the stamp unmoved. The record captures a named subset (backend,
  build type, archs, toolkit, host compiler, ISA floor, ggml commit); widening it (or hashing the conf construction
  itself) is the follow-up.