# REPORT-port-save-pingpong

**Plan:** `PLAN-port-save-pingpong.md` (1.3.8, shortlist-138 §3; base `saguaro/q1-port-save-pingpong` at `cde67168cb`, on q1-rel-137).  Code-only port of Strata PR #4411 ("session-file saves: ping-pong blocks + writer thread").
**Branch:** `saguaro/q1-port-save-pingpong`.  **Commits:** `e8afc4710d` (the port), `059d0cf7cd` (the tests), `6a3b1cfb6a` (the NOTICE credit).

## Audit: the PR applies

`gh pr view/diff 4411 -R Niko1221/Strata` (diff kept at `scratch/pr4411.diff`): four files, all present in this tree at
`engines/qfn/` (their `engine/` is our `engines/qfn/`):

- `engine/include/strata/core/conversation_file.hpp` -> `engines/qfn/include/strata/core/conversation_file.hpp`
  (`SessionWriteOptions` at :146, the PR's cited :156 region) - applies; our struct carries three members the PR's base
  does not (`room`, `deepest_checkpoint_only`, `cancelled`), none colliding.
- `engine/src/core/conversation_file.cpp` -> `engines/qfn/src/core/conversation_file.cpp` - `class FileSink` at :531
  (the PR's cited :527 region matches the pre-image line for line, plus our `cancelled` hook); `write_impl` at :1129
  (their :1137 region); `session_save_peak_bytes` here refactored into `session_save_peak_bytes_total` (:1293) - the
  PR's one-line buffer change lands there.
- `engine/src/core/conversation_file_test.cpp` -> `engines/qfn/src/core/conversation_file_test.cpp` - the PR's two test
  hunks' anchors (the phase-limit check's closing `}` and the peak-bytes window at 16-18 MiB) match verbatim.
- `engine/src/program/generate.cpp` -> `engines/qfn/src/program/generate.cpp` - the RAM-preflight comment is at
  :24085 here (their :20499; same text), comment-only change.

## What changed

**`engines/qfn/src/core/conversation_file.cpp`** (commit `e8afc4710d`): `FileSink` ping-pongs two 16 MiB buffers with a
lazily started writer thread - the producer copies block N+1 out of the K/V sources while the writer drains block N to
the OS, waiting on disk only when both buffers are busy (at most one block behind).  Deliberately unchanged, as the PR
states: the byte stream (same fixed block order), the fault latching and publish (a writer-side `write_all` failure
merges into the same `f.error()`/`kind()` channel after a clean join; the temp file is never published), and
`finish()` (pad -> truncate -> sync -> close) only after `join_writer()`.  New: the save RAM preflight reserves
2 x kBlock (`session_save_peak_bytes_total`); if the writer thread cannot start (`std::system_error`, or the new
tests-only `"writer_thread"` fault seam) `FileSink` falls back to `drain_sync()` - the exact old serialized path.
`write_impl` wires the two new option seams.  Includes: `<atomic>`, `<condition_variable>`, `<mutex>`, `<thread>`.

**Adaptation to this tree (the one place the port is not the PR verbatim):** our `FileSink` has a `cancelled` hook the
PR's base does not (`SessionWriteOptions::cancelled`; --session-dir's take-back, `session_dir.cpp:540/:677/:776`).
The serialized `drain()` checked it before every block write; the pipelined `hand_off()` checks it at the same
granularity - on the producer's thread, at every block boundary (`conversation_file.cpp:594`) - and `finish()` keeps
its own check after the join.  The callback is never called from the writer thread (it stays producer-thread-only, as
before; the session-dir callbacks are relaxed atomic loads, and the engine's progress feeds are watchdog calls that
must stay on the serve thread - `report_written()` keeps every report on the caller's thread).

**`engines/qfn/include/strata/core/conversation_file.hpp`** (same commit): the `SessionWriteOptions` comments and the
tests-only `block_span` hook, verbatim from the PR.

**`engines/qfn/src/program/generate.cpp`** (same commit): the RAM-preflight comment's "the 16 MiB write buffer" ->
"the two 16 MiB write buffers (the pipelined FileSink)" - comment only, as in the PR.

**`engines/qfn/src/core/conversation_file_test.cpp`** (commit `059d0cf7cd`): the PR's three test blocks verbatim -
the pipeline witness (a full block's OS write BEGINS during a source read, causally impossible serialized), the
mid-pipeline write fault (unchanged error/publish/temporary channel), the starved writer (fallback completes, no
overlap witnessed) - plus the peak-bytes window 16-18 -> 32-34 MiB.  One addition beyond the PR: an explicit
`#include <tuple>` (the PR's tests use `std::tuple`/`std::get` and rely on a transitive include; libstdc++ does not
guarantee it).  The golden format checks (`kGoldenSize`/`kGoldenHash`) and every existing check run untouched.

**`NOTICE.md`** (commit `6a3b1cfb6a`): the MIT credit for Strata PR 4411, in the house's entry style, naming the
`cancelled` adaptation.

**No default-off switch is owed:** the plan puts output-changing parts behind one, and this port changes no output -
the byte stream is identical by construction (fixed block order) and the twin check pins it byte for byte; the golden
format tests pass untouched.  The only behaviour change is wall-clock (the overlap) and the progress reports' phase
(they follow real movement now instead of leading by up to one block - the PR's stated semantics, and the hpp's
contract comment updated to say so).  The session log's append writer (format v3, `session_log.cpp`) is a different
mechanism the PR does not touch and this port does not touch.

## Tests run (off-card, CPU-only build, one module at a time)

Build: `scratch/build-save-pingpong` (`-DSAGUARO_BUILD_CONVERSATION_TESTS=ON`, Ninja, Release, CUDA/HIP off;
`scratch/` is git-ignored).  Every target that compiles the touched module (`conversation_file.cpp`), run one at a
time:

- `conversation_file_test`: **267 checks green** - the 17 new pipeline checks among them, and the untouched golden
  format checks.
- `session_save_reclaim_test`: **124 green**.
- `session_dir_test`: **191 green** (same count as before the port; this is the module that exercises the `cancelled`
  hook through the take-back and exit-deadline paths).
- `session_log_test`: **85 green** (the two "session log: saved with..." lines are the test's expected output).
- `loop_adapter_test`: **344 checks, 0 failed**.
- ThreadSanitizer (the PR's own gate, repeated here because the adaptation adds cross-thread interaction):
  `scratch/build-save-pingpong-tsan` (`-fsanitize=thread`, `-DSTRATA_NO_RLIMIT_TEST`): `conversation_file_test`
  **264 checks green, 0 ThreadSanitizer warnings**.  The 3 checks the define skips are the fork+RLIMIT_AS low-memory
  child test: under TSan the child's shadow mappings cannot fit the address-space limit, so the child exits non-zero -
  an environment artifact of the sanitizer, not of the port (the test already guards `__SANITIZE_ADDRESS__` the same
  way; the TSan guard name `STRATA_NO_RLIMIT_TEST` is the preprocessor macro the test itself checks).

Off-card checks the plan names:

- `generate.cpp` syntax/compile: `g++ -fsyntax-only -std=c++20` (CUDA 13.1 headers, the build's fetched ggml headers,
  `-DSTRATA_VERSION -DSAGUARO_Q6K_EXPERTS=1 -DSAGUARO_HAVE_DFLASH2=1`): zero diagnostics, exit 0 - as in the
  slot-picture-saves run.  `nvcc` 13.1 has no `-fsyntax-only`; the nearest compile-only pass, `nvcc -c` to a
  scratch object: exit 0, zero diagnostics.  No `hipcc` on this box.  Nothing was run on a GPU.
- `tools/check_non_linux.py`: **30 of 31 sources checked clean, 1 skipped** - `conversation_file.cpp` compiles in both
  the Linux and the non-Linux (macOS/Metal) world and defines the same `strata::` symbols.  The skip is `mtp.cpp`
  (wants a llama.cpp checkout via `--ggml-dir`; a file this port does not touch).

## Open questions

- The full engine build (nvcc device compile, the .cu kernels, the link) was not run off-card, as ever; the
  `generate.cpp` change is a comment, but the box must compile the tree.
- Windows was not compiled here: the port uses only standard `<thread>`/`<mutex>`/`<condition_variable>`/`<atomic>`
  (all fine under `WIN32_LEAN_AND_MEAN`, which the file already defines), and `check_non_linux.py` covers the macOS
  half; a Windows CI run is the remaining proof.
- The writer thread is one per in-flight save, started lazily and joined in `finish()`/the destructor; the preflight
  now reserves 2 x 16 MiB.  On a constrained host the `std::system_error` fallback keeps the old behaviour, so the
  pipeline can never crash a save - but a host that cannot start one thread per save silently loses the speedup.
- The ~110 -> 500+ MB/s numbers are the PR's (the owner's bcachefs desktop host); this tree's own throughput was not
  measured off-card (the CPU test boxes' disks are not the target storage).

## Manager GPU list (<= 5 min)

1. **Engine build (CUDA and/or HIP flavor):** compile the tree after the port (off-card we could only syntax/compile
   -check `generate.cpp`).
2. **On-card save smoke:** any short run that reaches a session-file save with `--session-dir` - e.g. the
   restart-saves `disk` step's shape (`tools/qwen4/vision_smoke.py --config "$CFG" --saves`) or one prompt past the
   turn-save threshold, then a restart: the save must succeed, the conversation must read back, and if the engine
   logs the save's MB/s, report the line (the port's whole point is the throughput).  No new gate expected: the bytes
   on disk are identical, so every existing save/restore check is the check.

## Notes

Off-card only: no engine run, no card test, no `nvidia-smi`, no GPU work of any kind.  Stayed inside the worktree;
scratch files (the two build dirs, the PR diff, the logs) under `scratch/`.  Relative paths only; no `cd`, no
`git stash`, no `git add -A`, no sub-agents.  `serve/qfn_engine.py` untouched (no re-extraction owed).  The PLAN was
not committed (it is untracked); this REPORT is committed force-added past the shared `info/exclude` (`REPORT-*.md`),
the house way.