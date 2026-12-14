# REVIEW-RESULT - faster-cold-load (round 2, after the fixes)

**VERDICT: MERGE** - every round-1 finding is fixed and verified in the tree: MEDIUM-1 (the prefault
zeroing a re-bound shared arena) by propagating reserve()'s freshness (3c6cf03f7c), NIT-2 (std::terminate on
thread-creation failure) by the try/catch serial-touch fallback (68f45f841e), NIT-1 (the report's note string)
and NIT-3 (the "three constructors" phrasing) in 942e2a1e22. No new correctness findings; the feature-off path
stays byte-identical and every CPU-only test reproduces here. Two INFOs below, neither needing action.

Reviewed `git diff bb4060d8ad9b2a6fd36d512b2cfeb6c4be53054b..HEAD` (7 commits: 78a5a01a52 the port,
c106061cad the report, c8a501a262 the round-1 review, 3c6cf03f7c + 68f45f841e + 942e2a1e22 the fixes,
befb78c3ba FIX-REPORT; 11 files, +717/-166) read-only against PLAN-faster-cold-load.md,
REPORT-faster-cold-load.md and FIX-REPORT.md. No GPU touched: no CUDA/HIP test binary, no engine, no
nvidia-smi; the platform TUs were built with g++ only (no nvcc in this container, as round 1 recorded).

## Round-1 findings - verification

### MEDIUM-1 (FIX-FIRST) - FIXED (3c6cf03f7c), verified

* `reserve()` gained the freshness out-param: `*fresh_arena = shared_file.empty()` up front
  (engines/qfn/src/core/pinned.cu:156), overwritten on the POSIX shared-file path by
  `st.st_size == 0` (pinned.cu:234-235) - a re-bound existing file is NOT fresh, a file THIS call creates
  is (the round-1 review's "propagating form"). The Windows path returns nullptr for any shared file
  (pinned.cu:159-162), so the up-front value (false for a non-empty shared_file) is the only one that
  matters there - conservative, correct.
* The five-argument constructor passes it through instead of the hard-coded true
  (pinned.cu:506-507, :516), so all three register_now prefault arms are gated on it: UMA whole-arena
  (pinned.cu:542), sliced/rejected tail (pinned.cu:604), refused-registration whole-arena (pinned.cu:633) -
  each `if (fresh) prefault_before_lock(...)`.
* The ByNeed constructor gates its pin-by-need holes on the same flag (pinned.cu:649-650, :730) - same bug
  class, closed.
* `register_filled` keeps the old behaviour through the defaulted `fresh = false`
  (engines/qfn/include/strata/core/pinned.hpp:108-112, pinned.cu:531/:533); the FillFirst and Deferred
  constructors never pass the out-param (pinned.cu:522, :742) and never prefault.
* Failure paths are safe: if reserve() returns nullptr after setting arena_fresh (e.g. header mismatch at
  pinned.cu:257-283, mmap failure :289-292), every prefault site is behind a non-null `base` check
  (pinned.cu:535, :552; ByNeed returns at :656) and prefault_before_lock itself null-checks (pinned.cu:134).
* The shared-arena scenario the round-1 review traced is now excluded: the loader hands a shared file to
  exactly the five-arg constructor (engines/qfn/src/core/expert_source.cpp:6812-6816; the other modes require
  `shared_arena_file.empty()`, :6742/:6794/:6802/:6808), so with SAGUARO_ARENA_PREFAULT=1 +
  --shared-expert-arena on a file a peer filled, B's constructor takes fresh=false and no prefault fires.
  The switch doc (pinned.cu:111-113), register_now's doc (pinned.hpp:109-112) and REPORT §4.1's owed card
  list (REPORT-faster-cold-load.md:175-181) all state the exclusion / preservation arm. The 0x5a
  preservation contract (engines/qfn/src/core/pinned_shared_test.cpp:31-36) is no longer at risk from this
  port.

### NIT-1 - FIXED (942e2a1e22), verified

REPORT-faster-cold-load.md:168-171 now carries the string the code emits -
`; prefaulted X.X GiB on N threads before the lock (SAGUARO_ARENA_PREFAULT)` (pinned.cu:138-139, "thread"
singular at width 1) - so a manager grepping the log for the report's string finds the line. The code's
string was left as-is (the round-1 review offered either side).

### NIT-2 - FIXED (68f45f841e), verified

engines/qfn/src/platform/memory.cpp:308-312: `pool.reserve` + the `emplace_back` loop are wrapped in
try/catch(std::system_error) with `<system_error>` included (:20). On exhaustion the already-created
joinable threads stay in the pool (no unwind through joinable threads -> no terminate), the calling thread
drains the remaining chunks via `worker()` (:313) and the pool is joined (:314) - the serial touch is the
fallback, so the header's "the region is left populated whatever the outcome"
(engines/qfn/include/strata/platform/memory.hpp:41-42) now holds. The 4/1/64-thread prefault cases still
pass on the rebuilt standalone binary (below).

### NIT-3 - FIXED (942e2a1e22), verified

REPORT-faster-cold-load.md:40-51 now says only the five-argument constructor passes register_now's `fresh`
flag, the (bytes, slice) overload delegates to it, and the ByNeed constructor prefaults its holes directly -
and records the MEDIUM-1 fix's freshness propagation. The §1.1 line-number caveat (REPORT:21-22) is
accurate: the fix commits did shift the cited lines.

## New findings

None at FIX-FIRST or NIT level. Two INFOs, no action owed:

* **memory.cpp:309 - `pool.reserve` could throw std::bad_alloc, which the catch does not cover.** At the
  only call site the width is clamped to 1..32 (pinned.cu:124-131), so the reservation is <= 31 thread
  objects and bad_alloc is not reachable in practice; a future caller passing a huge `threads` would see the
  exception propagate (pool empty at that point, so no terminate - but the header's "whatever the outcome"
  promise would be broken for that caller). Inherent to the API shape; noting it, not fixing it.
* **The freshness decision is a per-process check at reserve() time (pinned.cu:234).** Two engines starting
  concurrently on a NOT-yet-created shared file would both see st_size == 0 and both treat it as fresh. That
  race predates this diff (both would ftruncate/fill the same file regardless of the prefault) and the
  shared-arena protocol serialises creation in practice; the prefault's zero-writes add no new failure mode
  inside that window. Out of scope, recorded for completeness.

## Verified clean (evidence, this run)

* **Feature OFF is byte-identical.** Every new statement is gated: prefault_before_lock returns before
  touching `note` (pinned.cu:134), the four call sites sit behind `if (fresh)` / `if (arena_fresh)`
  (pinned.cu:542, :604, :633, :730), register_filled keeps the defaulted false (pinned.hpp:112,
  pinned.cu:531), reserve() writes the out-param only when the caller passes one (pinned.cu:156, :235), and
  memory.cpp only ADDS a function (:271-316) plus includes. serve/qfn_engine.py and
  engines/qfn/serve/server.py are untouched (diff stat) - the generated-file rule is moot;
  serve/env_switches.py:30-31 is generator output and `tools/gen_env_switch_table.py --check` -> rc 0 here.
* **Locks / threads / stdout.** prefault_writable takes no locks (no nested-acquire surface); its threads
  only write zero bytes and print nothing (no stdout interleaving); all are joined before return
  (memory.cpp:313-314), including on the NIT-2 fallback path. The register_slices tail deliberately carries
  no prefault and says why (pinned.cu:773-774): that thread runs beside the fill's readers. The ByNeed
  holes' prefault runs before their lock_resident_ranges on the constructor thread (pinned.cu:730-731),
  before any reader exists.
* **Tests really exercise the change, and every named CPU-only run reproduces here, one at a time:**
  1. standalone g++ build (memory.cpp + memory_test.cpp, -std=c++20 -Wall -Wextra -pthread; the CMake
     target links the GPU runtime, not touched): build rc 0, the only warning the PRE-EXISTING
     -Wparentheses at memory_test.cpp:190. The new prefault cases PASS (memory_test.cpp:112-180): 4 threads
     - bytes untouched (zero), pages all resident, fresh region 0-of-16384 resident before; 1-thread
     (serial) and 64-thread (more threads than 8 MiB chunks) paths pass the same checks; the null/zero
     no-ops do not crash. The module's standing lock_resident check fails on this container's 8 MiB
     RLIMIT_MEMLOCK - PRE-EXISTING, re-verified here by building bb4060d8ad's untouched pair the same way
     (identical failure, identical line). The NIT-2 catch branch and the pinned.cu wiring are not
     reachable off-card (thread-exhaustion injection / CUDA types) - read-reviewed, disclosed, card-listed.
  2. tools.test_repeatable_switches: 5 tests OK (the two new switches NEUTRAL,
     tools/test_repeatable_switches.py:121-122; lists clean, nothing stale).
  3. serve.test_legacy_env_warn: 13 tests OK (/opt/llm/saguaro/.venv/bin/python - the system python lacks
     jinja2, pre-existing), i.e. serve/env_switches.py is current with the scan.
  4. tools.test_settings_doc: 5 tests OK (the new names are engine-side development switches; no
     docs/SETTINGS.md row owed).
  5. tools/check_hip_compat.py: rc 0 (no CUDA name added to the HIP-compiled sources; the tool's
     SyntaxWarning is pre-existing).
  6. tools/gen_env_switch_table.py --check: rc 0.
* **The report's verdicts stand, corroborated by the cited code** (round-1 evidence re-checked): the
  split-read half has no single >= 16 GiB read unit to split (the bulk loads run per layer/expert/NUMA node,
  expert_source.cpp:6839 area; the 26.8 GiB PLE table is read row by row), and ple_reader delegates to
  platform::DirectFile (engines/qfn/src/ngram/ple_reader.cpp:109/:166 -> O_DIRECT open
  engines/qfn/src/platform/direct_file.cpp:313, 16-thread pool :319-320) - the plan's "PLE reader has NO
  O_DIRECT" premise does not hold on this tree, so the DOES-NOT-APPLY / ALREADY-HAVE verdicts and the
  ranking-correction note (REPORT §1.2, §1.3, §5 item 2) are the right call. Round-1's INFO on open
  question 3 (threads-vs-readers on the Linux experts.bin fallback) is untouched, still flagged-not-taken.
* **The pinned.cu change is not compiled in this container** (no nvcc; round-1 INFO stands): the MEDIUM-1
  edit is mechanically small (one out-param, two call sites, one gate) and was read-reviewed here; the nvcc
  compile heads the manager's build list below.
* **Attribution**: NOTICE.md:425-441 credits ikawrakow/ik_llama.cpp PR #3096 (3fb19c50e710; llama.cpp fork,
  MIT, (c) the ggml authors), states no upstream code was copied, and records the second half's absence -
  per the plan's credit rule.
* **Hygiene**: each fix commit touches only its own finding's files (3c6cf03f7c: pinned.cu/pinned.hpp +
  REPORT; 68f45f841e: memory.cpp; 942e2a1e22: REPORT; befb78c3ba: FIX-REPORT.md); named-path adds, no
  attribution trailers, nothing under scratch/ committed; no paths outside the repo and no secrets in the
  diff (the report's /data/llm/saguaro-q1-up-forks-1213 reference is the plan's own citation of the source
  audit, not a path the code reads).

## GPU tests owed - left to the manager (none run here)

1. **Compile**: pinned.cu under nvcc (the MEDIUM-1 edit was not compiled in either container - no nvcc
   here), ahead of the card items on the build list; then the full CMake/ctest build.
2. **Prefault A/B on a host whose arena takes a serial lock** (REPORT §4.1 item 1, as amended): shape A
   (sliced tail: SAGUARO_ARENA_PIN_GIB=4, arena >= ~12 GiB) or shape B (whole-arena UMA lock:
   SAGUARO_ARENA_PIN_GIB=none); arms SAGUARO_ARENA_PREFAULT=0 vs =1, optionally width 1/8/32; cold start,
   server-ready timing + the arena note line carrying the NIT-1 string in the =1 arm and nothing of the
   kind in the =0 arm; bar: server-ready equal-or-better in the =1 arm AND the greedy 8/8 answers
   IDENTICAL across the arms. Runs WITHOUT --shared-expert-arena on an existing file (there the prefault
   is a no-op by design and the arm would measure nothing).
3. **Shared-arena preservation arm** (MEDIUM-1): engine A fills the shared file and serves from it
   (pinned_shared_test's 0x5a contract); engine B starts on the same file with SAGUARO_ARENA_PREFAULT=1 -
   B's arena note carries NO prefault text, A's answers stay correct throughout.
4. **Feature-off no-op check** (REPORT §4 item 2): default start, no new env - no prefault text, start
   timing matches the base build.
5. **The up-forks §9 item 5 repro** (REPORT §4 item 3) with the correction: only the prefault half is
   reproducible here (the split-read half has no counterpart on this tree); the serial-lock arms above,
   not the default registration-succeeds path.

REVIEW-RESULT.md is the only file written and committed (named-path add; nothing under scratch/ committed -
the base-pair build outputs live there, gitignored). No GPU, no engine, no full suite; no sub-agents; no
questions asked; relative paths only, no cd, no git stash, no git add -A; scratch under scratch/review-fcl/.