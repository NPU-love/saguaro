# FIX-REPORT.md - faster-cold-load: response to REVIEW-RESULT.md (VERDICT: FIX-FIRST)

Scope: every FIX-FIRST finding and the cheap nits of REVIEW-RESULT.md, fixed and committed one per finding
(three commits on saguaro/q1-faster-cold-load: 3c6cf03f7c MEDIUM-1, 68f45f841e NIT-2, 942e2a1e22 NIT-1+NIT-3).
No GPU of any kind: no CUDA/HIP test binary, no engine, no nvidia-smi; the GPU tests owed are listed at the
bottom for the manager.  CPU-only tests re-run (below), the plan names no test module so the off-card test
the port itself produced (platform_memory_test's prefault cases, standalone g++ build) is the one re-run.
Relative paths only; no cd, no git stash, no git add -A, no sub-agents; scratch under scratch/fcl-fix/.

## FIX-FIRST

### MEDIUM-1  The prefault zeroed a re-bound shared arena a peer engine may be serving from - FIXED (3c6cf03f7c)

What the review found: the five-argument PinnedArena constructor passed `/*fresh=*/true` unconditionally
(pinned.cu:502 at the reviewed tree) and reserve()'s fresh-file-vs-rebound distinction (`st.st_size == 0`)
was never propagated, so with SAGUARO_ARENA_PREFAULT=1 + --shared-expert-arena on a file engine A already
filled and is serving from, engine B's constructor wrote one zero byte per page across the shared mapping
(whole arena on the UMA arm, the unregistered tail on the sliced/rejected arm) while A read - silent wrong
outputs or crashes in A, nothing logged.

What changed (engines/qfn/src/core/pinned.cu, engines/qfn/include/strata/core/pinned.hpp):

* `reserve()` gained an optional freshness out-param (`bool* fresh_arena = nullptr`): true for an anonymous
  mapping and for a shared file THIS call creates (`st.st_size == 0`, the review's second suggested shape,
  so a first engine over a new file still gets the prefault), false for a shared file that already existed.
* The five-argument constructor passes that flag to `register_now(bounds, max_pinned_bytes, arena_fresh)`
  instead of a hard-coded true - the review's fix, in its propagating form.  All three prefault arms inside
  register_now (UMA :528->:542, sliced tail :590->:604, refused-registration :619->:633 at the fixed tree)
  are thereby gated on it.
* The ByNeed constructor's pin-by-need holes are gated on the same flag (same bug class; the loader does
  not present that constructor with a shared file today - expert_source.cpp:6742/:6802/:6808 require
  `shared_arena_file.empty()` - but the constructor takes one, so the hole prefault is no longer
  unconditional).
* The switch's doc block (pinned.cu:111-113 at the fixed tree) and register_now's `fresh` doc
  (pinned.hpp:108-112) state the exclusion, per the review's "or to the switch's doc".
* REPORT-faster-cold-load.md's owed card list (§4 item 1) gained the exclusion: the prefault A/B runs
  WITHOUT --shared-expert-arena on an existing backing file (the prefault is a no-op there and the arm
  would measure nothing), or adds the preservation arm - engine A fills the shared file and serves from it
  (pinned_shared_test's 0x5a contract), engine B starts on the same file with =1, B's arena note must carry
  NO prefault text and A's answers stay correct throughout.

Why not compiled here: no nvcc in this container (the review's INFO recorded the same); the change is
read-reviewed, mechanically small (one out-param, two call sites, one gate), and the feature-off path stays
byte-identical (with the switch off, prefault_before_lock returns before writing anything regardless of the
flag).  The off-card gap is inherent (CUDA types) and was already card-listed; the card list now carries
the shared-arena arm/exclusion on top.

## NITs

### NIT-1  The report's expected note string did not match the code - FIXED (942e2a1e22)

REPORT-faster-cold-load.md §4 item 1 now carries the string the code actually emits
(`; prefaulted X.X GiB on N threads before the lock (SAGUARO_ARENA_PREFAULT)`, "thread" singular at width
1 - pinned.cu's prefault_before_lock), so a manager grepping the log for it finds the line.  The code's
string was left as-is (the review offered either side; the code's wording is the more informative one).

### NIT-2  prefault_writable could std::terminate on thread-creation failure - FIXED (68f45f841e)

engines/qfn/src/platform/memory.cpp: `pool.reserve` + the `emplace_back` loop are wrapped in
try/catch(std::system_error) with `<system_error>` included explicitly.  On exhaustion the already-created
joinable threads stay in the pool (unwinding through them would destroy joinable threads -> std::terminate,
contradicting memory.hpp's "the region is left populated whatever the outcome"); `worker()` then drains the
remaining chunks on this thread and the pool is joined - the serial touch is the fallback, so the region is
left populated whatever the outcome, as the header promises.  Verified with the report's standalone g++
build (below): the prefault cases still pass on the 4/1/64-thread paths.

### NIT-3  Report phrasing "the three constructors pass true" - FIXED (942e2a1e22)

REPORT-faster-cold-load.md §1.1 corrected: of the constructors only the FIVE-ARGUMENT one passes
register_now's `fresh` flag - the (bytes, slice) overload delegates to it, and the ByNeed constructor does
not go through register_now at all (it prefaults its holes directly).  The corrected text also records the
MEDIUM-1 fix's freshness propagation, and a note under §1.1 records that the section's line numbers cite
the tree at 78a5a01a52 (the fix commits shifted some).

## INFO items (no action taken, as the review scoped them)

* The nvcc compile claim: not reproducible here (no nvcc on PATH); accepted as stated.  The MEDIUM-1 change
  to pinned.cu is NOT compiled anywhere in this run - the manager's build list should carry it ahead of the
  card items (same standing item the review's INFO noted for the original wiring).
* The pinned.cu wiring has no off-card test: inherent (CUDA types), disclosed in the report, card-listed;
  the owed card list now additionally carries the shared-arena exclusion/arm (MEDIUM-1).
* Env-switch style: unchanged by this run (no new switch reads).
* Open question 3 (threads-vs-readers on the Linux experts.bin fallback): real as described, correctly
  flagged-not-taken, out of this plan's scope - untouched.

## Tests run (CPU-only, one at a time) and results

1. **platform_memory_test, standalone g++ build** (`g++ -std=c++20 -Wall -Wextra -I engines/qfn/include`
   over memory.cpp + memory_test.cpp -pthread; the CMake target links the GPU runtime, which this run must
   not touch): the prefault cases PASS - 4 threads, 1 thread (serial) and 64 threads (more threads than
   8 MiB chunks): bytes untouched (zero), all pages resident, fresh region 0-of-16384 resident before;
   the null/zero no-ops do not crash.  The module's STANDING lock_resident check fails in this container
   (mlock against the 8 MiB RLIMIT_MEMLOCK) - PRE-EXISTING, verified identical with the untouched sources
   in REPORT-faster-cold-load.md §3.1 and re-verified by the review; unchanged by NIT-2.  Build warning:
   only the pre-existing -Wparentheses at memory_test.cpp:190 (the review's INFO).
2. **tools/check_hip_compat.py**: rc 0 - every CUDA name the HIP build compiles has a mapping, no new
   CUDA-only surface from the pinned.cu edit (the tool's SyntaxWarning is pre-existing).

Not run (and why): the full ctest / CMake build (links the GPU runtime - the manager's box); pinned.cu
compilation (no nvcc here); the other report-named modules (test_repeatable_switches, test_legacy_env_warn,
test_settings_doc, gen_env_switch_table --check) - no switch read, env table or settings doc was touched by
any fix commit, so their verdicts stand from the report and the review's re-runs.

## GPU tests owed - left to the manager (none run here)

1. **Compile**: pinned.cu under nvcc (the MEDIUM-1 change was not compiled in this container) - ahead of
   the card items on the build list, as with the original wiring.
2. **Prefault A/B on a serial-lock host** (REPORT §4 item 1, as amended): shape A (sliced tail:
   SAGUARO_ARENA_PIN_GIB=4, arena >= ~12 GiB) or shape B (whole-arena UMA lock: SAGUARO_ARENA_PIN_GIB=none);
   arms SAGUARO_ARENA_PREFAULT=0 vs =1, optionally width 1/8/32; cold start, server-ready timing + the
   arena note line (the NIT-1 string); bar: server-ready equal-or-better in the =1 arm AND the greedy 8/8
   IDENTICAL across the arms.  Runs WITHOUT --shared-expert-arena on an existing file.
3. **Shared-arena preservation arm** (new, MEDIUM-1): engine A fills the shared file and serves from it;
   engine B starts on the same file with SAGUARO_ARENA_PREFAULT=1 - B's note carries NO prefault text, A's
   answers stay correct throughout.
4. **Feature-off no-op check** (REPORT §4 item 2): default start, no prefault text, timing matches base.
5. **The up-forks §9 item 5 repro** (REPORT §4 item 3) with the correction: only the prefault half is
   reproducible here (the split-read half has no counterpart on this tree).

Hygiene: three fix commits + this report, named-path `git add` (this file force-added past the shared
info/exclude if it names FIX-*.md - the house way), no attribution trailers, nothing under scratch/
committed, no paths outside the worktree read, listed or written (the venv python was not needed this run).