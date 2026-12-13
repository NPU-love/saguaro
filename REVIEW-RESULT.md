# REVIEW-RESULT - port-save-pingpong

**Verdict: MERGE**

Reviewed `git diff cde67168cba1de508992100b75664a22f5af2f84..HEAD` (4 commits: `e8afc4710d` the port, `059d0cf7cd` the tests, `6a3b1cfb6a` the NOTICE credit, `4445f12e09` the REPORT; 6 files, +407/-22) read-only against PLAN-port-save-pingpong.md and REPORT-port-save-pingpong.md. No correctness bug found; nothing at nit level or above; four INFO observations below.

## What was checked

**Port fidelity.** The diff against the upstream PR (scratch/pr4411.diff, kept by the coder) matches hunk for hunk: the `SessionWriteOptions` comment changes and the `block_span` hook (engines/qfn/include/strata/core/conversation_file.hpp:159-169), the FileSink ping-pong (engines/qfn/src/core/conversation_file.cpp:535-706), the write_impl wiring (:1300, :1307), the peak-bytes change (:1408-1409), the three test blocks plus the 32-34 MiB window (engines/qfn/src/core/conversation_file_test.cpp:854-978, :998-1002), and the generate.cpp comment (engines/qfn/src/program/generate.cpp:24088-24089, comment-only). The one disclosed deviation - the `cancelled` check moved into `hand_off()` at conversation_file.cpp:594, where the PR's base had no such hook - is correct: the pre-port `drain()` (verified at the base commit) checked `cancelled` before every full-block write, and `hand_off()` checks it at the same granularity, on the producer's thread only (the writer thread never calls it; the session-dir callbacks at session_dir.cpp:540/:677/:776 are relaxed atomic loads already invoked from the writing thread before the port). `finish()` keeps its own post-join cancelled check (conversation_file.cpp:572). The `#include <tuple>` addition (conversation_file_test.cpp:17) is a real fix over the PR's transitive-include reliance, disclosed.

**Correctness of the pipeline.** Traced every interleaving: the two-buffer protocol (hand_off :593-615, run_writer :636-675) hands blocks down in fixed order - the byte stream is identical by construction, and the twin test pins it byte for byte (conversation_file_test.cpp:910). A writer failure latches under `m_`, abandons both slots (`ready_ = inflight_ = -1`, notify), and every later `hand_off()` short-circuits on `writer_failed_` (:605); `finish()` joins before touching `RawFile` or the pad buffer (:563-568), and the destructor joins again (:538) - no use of a buffer the writer can still touch. The failure path reaches the unchanged error/publish/temporary channel (write_impl :1322-1338, Publisher's destructor :516-519). The `std::system_error` fallback (`drain_sync` :618-635) is the old serialized path including the `write_fault` seam. No nested acquire of the non-reentrant `m_`: the only lock taken inside a locked section is the cv wait (which releases it), and `fail_with` under the lock takes no lock. The writer thread calls no callback that touches stdout, `progress`, `phase` or `cancelled`; `block_span` is tests-only and its test lambdas only push to vectors read after the join.

**Behaviour with the feature "off".** There is no switch and none is owed: the file bytes are unchanged (fixed block order; golden format checks at conversation_file_test.cpp:100-101/:190 untouched and passing among the 267). The only observable change is the intermediate progress values - INFO-2 below - which the report discloses and which keep the stdout protocol the serve side validates.

**Locks/threads/stdout.** One writer thread per in-flight save, lazily started (:595-601), joined in `finish()`/the destructor; concurrent saves have independent FileSinks. The `SESSION <done> <total>` stdout lines (generate.cpp:24033-24039) stay on the caller's thread, stay strictly increasing (`report_written` :678-681) and `done <= total`; the final line still ends at the file size. serve/qfn_engine.py:3300-3310's parser (monotonic `done`, `done > total` -> out of step) is satisfied, and its silence/heartbeat cadence (one line per block moved) is preserved. No other in-tree consumer parses the intermediate values (p40_sweep.sh's PER_SESSION is an unrelated variable).

**Generated file.** serve/qfn_engine.py untouched; its header (serve/qfn_engine.py:2) says it is the source - the generator tools/saguaro/extract_qfn_engine.py was deleted by an ancestor - so the re-extraction rule is moot and the report's "no re-extraction owed" is correct.

**Tests exercise the change.** The witness (conversation_file_test.cpp:854-921) is causally impossible on the serialized loop (a write's start can never fall inside a read window) and fails there; the writer-fault block (:924-941) pins the unchanged error/publish/cleanup channel; the starved-writer block (:943-978) pins the fallback and the absence of overlap; the peak window (:998-1002) matches 2 x kBlock.

**Housekeeping.** No paths outside the repo, no secrets (diff scan clean). Commits touch exactly their named files, one part each, no attribution trailers. NOTICE credit present (NOTICE.md:303-311) naming the adaptation. The report's numbers all reproduce on this box (below).

## Tests re-run here (CPU-only, one module at a time, build verified current with `ninja -n`)

- conversation_file_test: 267 checks, rc 0 (matches the report; the golden checks among them).
- session_dir_test: 191, rc 0 (the `cancelled`-hook module).
- session_save_reclaim_test: 124, rc 0.
- session_log_test: 85, rc 0 (the two "session log: saved with..." lines are the test's expected output).
- loop_adapter_test: 344 checks, 0 failed, rc 0.
- ThreadSanitizer, the PR's own gate, re-run here because the report's second TSan log (scratch/tsan-run2.log) is empty and the first (scratch/tsan-run.log) shows the expected OOM without the RLIMIT define: scratch/build-save-pingpong-tsan (both `-fsanitize=thread` and `-DSTRATA_NO_RLIMIT_TEST` confirmed in build.ninja), conversation_file_test **264 checks, 0 ThreadSanitizer output, rc 0** - the report's claim reproduces; the 3 missing checks are the fork+RLIMIT_AS child test the define skips (conversation_file_test.cpp:1019).
- tools/check_non_linux.py: 30 of 31 sources clean, 1 skipped (mtp.cpp, wants --ggml-dir) - matches the report; conversation_file.cpp compiles in both worlds with the same strata:: symbols.
- The generate.cpp syntax claims stand as disclosed (comment-only change; scratch/syntax-check-gpp.log and syntax-check-nvcc.log are empty = zero diagnostics; scratch/syntax-check.log records nvcc's missing -fsyntax-only). Not re-run here.

No GPU work of any kind was done in this review.

## Findings by severity

**FIX-FIRST:** none. **NIT:** none. **INFO:**

- INFO-1 (ordering of test seams only): the pre-port `drain()` checked `write_fault` before `cancelled`; `hand_off()` checks `cancelled` first (conversation_file.cpp:594) and `drain_sync()` re-checks `write_fault` (:619), so a save with both the `write`/`writer_thread` fault seam and a live `cancelled` now reports ECANCELED where the old code reported the injected errno. Test-seam-only interaction; the production error channel is unchanged and the fault test sets no `cancelled`. No action owed.
- INFO-2 (progress phase, disclosed): intermediate `SESSION` lines now carry the writer's completed bytes (lagging at most the blocks in flight) instead of the producer's committed bytes; monotonicity, the `done <= total` bound, the final line at the file size, and the per-block heartbeat cadence all hold (see above). The hpp contract comment (conversation_file.hpp:159-160) says so. Nothing in-tree parses the intermediate values.
- INFO-3 (disclosed in the report's open questions): on a host where the writer thread cannot start (`std::system_error`), the save silently runs serialized - correct, but the speedup is lost with no log line; and the preflight now reserves 2 x 16 MiB (conversation_file.cpp:1408-1409), which the generate.cpp preflight comment (generate.cpp:24088-24089) and the peak test (:998-1002) match.
- INFO-4 (process note, resolved here): the report's TSan claim had no surviving log (tsan-run2.log empty); re-run by this review, green (264/0). The first TSan attempt's OOM in tsan-run.log is the expected without-`STRATA_NO_RLIMIT_TEST` artifact the report describes.

## The manager's card list

The report's two items stand as written and complete: (1) the engine build (CUDA and/or HIP flavor) - off-card only generate.cpp's comment was compile-checked; (2) an on-card save smoke with --session-dir (the restart-saves `disk` step's shape), reporting the save's MB/s line if the engine logs it. The bytes on disk are identical, so every existing save/restore check is the check. This review adds nothing to the list.

REVIEW-RESULT.md is the only file written and committed by this review (the house way the base commit's review was committed); nothing else edited or committed; no GPU touched; no sub-agents; no questions asked; relative paths only; no cd, no git stash, no git add -A; scratch files under scratch/ (review-cf-test.log, review-sd-test.log, review-reclaim-test.log, review-sl-test.log, review-la-test.log, review-tsan-rerun.log, review-check-non-linux.log, diff-*.txt).