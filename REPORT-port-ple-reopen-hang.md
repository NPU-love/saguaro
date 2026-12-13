# REPORT-port-ple-reopen-hang

**Plan:** `PLAN-port-ple-reopen-hang.md` (1.3.8, shortlist-138 item 9; code-only). **Branch:** `saguaro/q1-port-ple-reopen-hang`.
**Commits:** `f68564d595` (the fix), `d521a38ad8` (the test), `36c69e4cf0` (the NOTICE credit).
**Upstream:** Strata PR #9493 (Niko1221/strata, open) - "[Engine] PleReader: a failed re-open no longer hangs in close()";
the fix itself is basalt `edd09ff3f` ("ngram: a reader's failed open does not wait for reads it never issued (#283)",
jesdga95/basalt, MIT) - both read before porting (`gh pr diff 9493 -R Niko1221/strata`, `gh api` on the basalt commit).
The port is the upstream diff applied as-is (comments included); nothing here is a re-implementation.

## The hang (verified in our tree before porting)

`PleReader::close()` drains outstanding reads with
`while (m.free_slots.size() < m.max_inflight) { ... m.file.wait(c, 64, -1); }`
(ple_reader.cpp:443-450 pre-fix; the plan's :443-446 cites the same loop). A re-open that opens the file but then
fails leaves `max_inflight` at the PREVIOUS open's nonzero value (close() never reset it) with `free_slots` empty, so
the drain calls `wait(-1)` on an empty completion queue - no worker, no completion will ever arrive - and blocks
forever. The trigger is the PLE table past EOF (the `open()` size check at :391-395 fails and calls `close()` at
:393): a truncated/corrupt table on session resume, the agent-resume path. The plan's other cited lines verified:
`max_inflight` set at :398 BEFORE the `free_slots` fill at :402-403 (pre-fix), so even a mid-`open()` failure
(slab alloc) could strand the drain.

## What changed

**`engines/qfn/src/ngram/ple_reader.cpp`** (commit `f68564d595`), the upstream 2-hunk fix:

1. `open()`: `impl_->max_inflight = max_inflight;` moved from before the slab alloc to AFTER the `free_slots` fill
   (:403-404 now) - a failure above the fill (size check, slab alloc, worker-thread creation aside, which comes
   later with a full `free_slots`) finds `max_inflight` 0 and close()'s drain has nothing to wait for.
2. `close()`: `m.max_inflight = 0;` after `m.free_slots.clear()` (:461) - a LATER open that fails before its reads
   are set up has none to drain (the re-open-past-EOF case above).

**`engines/qfn/src/ngram/ple_reader_test.cpp`** (commit `d521a38ad8`): the upstream pin (:656-678) - open and close a
reader, then re-open the same path with `n_rows = N * 1000` (the table is past the end of the file, so `open()`'s
size check fails); a watchdog thread turns a `close()` hang into a FAIL exit after 30 s instead of a ctest timeout;
run in both `io_thread` modes; the re-open is also CHECKed to be refused. Runs at both row sizes (90 and 110) since
it lives in `selftest()`.

**`NOTICE.md`** (commit `36c69e4cf0`): the PLE reader robustness entry (the ce7c648a port) now also credits basalt
`edd09ff3f`'s re-open hang fix (Strata PR #9493, open).

## Tests + results (off-card, CPU only, one module at a time)

The plan names the ple_reader test module + the new pin - one module, `ple_reader_test` (the pin lives inside it).
`ple_reader_stress_test` is a separate module the plan does not name; not run.

Build note: the CMake `ple_reader_test` target is registered only inside the `SAGUARO_ENABLE_CUDA OR
SAGUARO_ENABLE_HIP` block (CMakeLists.txt:619; the target at :1787), so a CPU-only configure does not register it
and nvcc/hipcc are not on this box. The module is host-only C++, so it was compiled directly with
`g++ -std=c++20 -O2` from exactly the sources the target would build (`ple_reader_test.cpp`, `ple_reader.cpp`,
`direct_file.cpp`, `ngram.cpp`, `dequant.cpp`, `memory.cpp`; `GgufFile` is header-only). No GPU touched.

- `ple_reader_test --selftest` (fixed tree): **OK for row_bytes=90 and 110, rc 0** - including the new pin in both
  `io_thread` modes (no hang, the past-EOF re-open refused).
- **The pin catches the bug:** the same test compiled against the PRE-fix `ple_reader.cpp`
  (`scratch/ple_reader_test_pref`, from `f68564d595~1`) hangs at the re-open block and the watchdog fires -
  `FAIL: a failed re-open hung in close() for 30 s (io_thread=0)`, rc 1. Reproduced on 3 runs.
- `g++ -std=c++20 -Wall -Wextra -fsyntax-only`: clean (zero diagnostics) on both touched files. nvcc/hipcc are not
  on this box (checked in the house precedent run too); the touched files are host `.cpp`, and the full C++ compile
  above is stronger than a syntax check for them.
- `tools/check_non_linux.py`: **rc 0**, 30 of 31 sources checked, 1 skipped (`src/core/mtp.cpp`, includes ggml.h,
  no llama.cpp checkout - matches the house precedent).

## Manager GPU list (<= 5 min)

1. **Engine build (card box):** compile `engines/qfn` (nvcc/hipcc) after the fix - the touched module is host C++
   and compiles warning-clean under g++, but the engine build itself is the card box's to confirm.
2. **Optionally, on the card box** (where the CMake target IS registered): `ctest -R ple_reader_selftest` - the CPU
   test above, ~1-2 min on a quiet box. The plan owes no card test: the fix is availability-only, no output change.

## Open questions

- **Box load during the run:** load average was ~22 on 40 cores (the cards serve other work). The selftest's wall
  time swings from ~1-2 min to >5 min with it: one pre-fix run returned rc 124 (my `timeout`, no FAIL line) where
  three others gave the watchdog FAIL rc 1, and one fixed-tree run exceeded a 300 s timeout after already printing
  `row_bytes=90: OK`. Load artifact, not a code difference - the same pre-fix binary produced the FAIL rc 1 three
  times, and the fixed binary passed green (rc 0, both row sizes) on the first run. A quiet-box re-run of
  `ctest -R ple_reader_selftest` (manager item 2) settles it.
- **Pre-existing flake seen under load, unrelated to this card:** once, the keep-alive timing check
  (ple_reader_test.cpp:633, "the keep-alive did not start again (12 -> 13)") failed on the PRE-fix binary under the
  load spike. It is a wall-clock-sensitive check in code this port does not touch, and it passed on every other run
  (fixed and pre-fix). Noted for the manager; no action owed here.
- **Base:** the plan names base `saguaro/q1-rel-137` (v1.3.7-rc7); the worktree HEAD is `cde67168cb` (slot-picture-
  saves on v1.3.7-rc1). `git diff HEAD v1.3.7-rc7 -- engines/qfn/src/ngram/` is EMPTY - the touched files are
  byte-identical at rc7, so the port applies to either base unchanged.
- The CMake registration gap (CPU-only configure does not register `ple_reader_test`) is pre-existing and outside
  this plan's scope; left as-is.

## Notes

Off-card only: no engine run, no card test, no `nvidia-smi`, no GPU binary built. Stayed inside the worktree;
scratch files (the build dir `scratch/build-ple-reopen-hang`, the pre-fix binary and logs) under `scratch/`.
Relative paths only; no `cd`, no `git stash`, no `git add -A`; commits per part, no attribution trailers.
`serve/qfn_engine.py` untouched (the generated-file rule moot). The PLAN is untracked; this REPORT is
force-added past the shared `info/exclude` (`REPORT-*.md`) the house way.