# REPORT-faster-cold-load

Task: PLAN-faster-cold-load.md - the first (and only) item of the excerpt it quotes: up-forks-1213 top-8 #8,
**I9 - faster cold load + the standing PLE gap** (ik_llama #3096, 3fb19c50e710; REPORT-up-forks-1213.md
§3.2 I9, §1.5 item 9, §4 #8, §9 item 5).  Base: saguaro/q1-faster-cold-load off int-1310a (HEAD bb4060d8ad
at start).  The source REPORT is not in this worktree's tree; it was read from this repo's git history
(`git show 0a22a7d0aa:REPORT-up-forks-1213.md`, the ref saguaro/q1-up-forks-1213's tip) and copied to
scratch/faster-cold-load/REPORT-up-forks-1213.md (scratch/ is gitignored; nothing under scratch/ is
committed).  Its full section for this item was read before any code: §3.2's I9 row (the two techniques:
parallel pinned-buffer prefault - MADV_POPULATE_WRITE serialises ~40 GB/s regardless of threads, parallel
touching ~120 GB/s, 387 GiB 10.7 -> 3.4 s - plus 8-thread interleaved 64 MiB O_DIRECT split reads for
tensors >= 16 GiB, read phase 36.6 -> 30.2 s; net 62.7 -> 45 s server-ready on DS4.1 UD-IQ3_S 424 GB RAID0
with greedy answers 8/8 IDENTICAL), §1.5 item 9 (the PLE-reader claim), and §4 #8's Action line ("M port -
prefault threads + split O_DIRECT reads into the expert loader; a separate S for O_DIRECT in ple_reader;
their 8/8-identical gate is our parity gate").

## 1. Verdicts (the plan's three parts)

### 1.1 Prefault threads (M-a): PORTED - commit 78a5a01a52

(NOTE: this section's line numbers cite the tree at 78a5a01a52; the review fixes - MEDIUM-1 3c6cf03f7c and
NIT-2 68f45f841e - shifted some of them.  FIX-REPORT.md maps finding to change.)

The technique was genuinely absent (zero hits for prefault/POPULATE_WRITE/interleav in the cited files,
re-verified this run).  It is now ported in upstream's shape, opt-in:

* `strata::platform::prefault_writable(void*, uint64_t, int)` - include/strata/platform/memory.hpp:33-43
  (doc), src/platform/memory.cpp:270-306 (implementation).  Writes one ZERO byte per page from N threads
  over 8 MiB chunks taken from one counter (the loader's own chunk size).  Zero, not a sentinel: a fresh
  anonymous/VirtualAlloc region reads zero anyway, so the prefault leaves the region's bytes exactly what
  they were - the arena's never-written tail blob (the one-blob spare a whole-slot copy may read into,
  expert_source.cpp:6727-6728) included.  The port is therefore byte-neutral by
  construction, which is the strongest form the 8/8-identical parity gate can take.  `threads` < 2 touches
  serially - upstream's GGML_CUDA_HOST_PREFAULT_THREADS=1 restore shape.
* The wiring, engines/qfn/src/core/pinned.cu (the pinned arena, the plan's second anchor): the switch
  SAGUARO_ARENA_PREFAULT=1 (default off, like SAGUARO_PARALLEL_LOAD - a new behaviour behind a switch per
  the plan) and the width SAGUARO_ARENA_PREFAULT_THREADS (default 8, clamped 1..32), the 8 GiB floor
  (upstream's threshold), the helper and the note line at :101-138; the call sites are the arena's
  SERIAL-POPULATE paths only:
  - the UMA / working-set lock of the whole arena (register_now's arena_no_register arm, :528),
  - the sliced-registration tail lock (:590) and the refused-registration whole-arena lock (:619) - both
    gated on register_now's new `fresh` parameter (include/strata/core/pinned.hpp:108-111).  NIT-3 correction
    (the original text said "the three constructors pass true"): of the constructors only the FIVE-ARGUMENT
    one passes it - the (bytes, slice) overload delegates to it, and the ByNeed constructor does not go
    through register_now at all (it prefaults its holes directly, :711-714).  What the five-argument
    constructor passes is not an unconditional true but reserve()'s freshness out-param (MEDIUM-1 fix,
    commit 3c6cf03f7c): a re-bound shared-file arena is NOT fresh - a peer engine may be serving live
    expert data from its pages.  register_filled passes false
    (:517 - its arena already holds expert data, and writing it would corrupt the load),
  - the pin-by-need holes before their lock_resident_ranges (:711-714 - that constructor also runs before
    the load; the MEDIUM-1 fix gates the prefault on the same freshness flag).
  - register_slices' tail lock is deliberately NOT wired (:757-758 carry the comment): that thread runs
    beside the load's readers, which may be writing the very pages - a prefault's writes would race the
    fill.
* Why only these paths: the tree's main cold-load paths already populate in parallel, which is why the
  switch is opt-in and why the default path needs no prefault.  The default (register-before-fill) path's
  pages are faulted in by the load readers' own memcpy/pread (expert_source.cpp:6932-6936 -> the workers at
  :6440-6488 / pinned.cu:990); the SAGUARO_PARALLEL_LOAD path's pages are faulted in by its per-node
  readers (expert_source.cpp:6556-6592, `pin_this_thread` + pread straight into the arena) with the
  registration paced behind the fill (SAGUARO_PARALLEL_LOAD_REGISTER=overlap, :6856-6907).  The serial
  residue is exactly the mlock/VirtualLock walks above - mlock being the kernel-side twin of the
  MADV_POPULATE_WRITE serialisation upstream measured.

### 1.2 Split O_DIRECT reads of huge tensors (M-b): DOES-NOT-APPLY - no code

Upstream's (b) split one >= 16 GiB tensor (their 150 GiB per-layer embedding table) that ONE worker read,
into 8 threads of interleaved 64 MiB O_DIRECT chunks.  This tree's expert loader has no single read unit
that large and no single-worker read phase to split:

* the GGUF bulk load runs per layer on `readers` threads - 16 when the unbuffered rule says so
  (expert_source.cpp:6839), the workers pulling layers from one counter (expert_source.cpp:6450-6488);
* the SAGUARO_PARALLEL_LOAD path runs per layer per expert on per-NUMA-node thread groups
  (expert_source.cpp:6530-6596: one group per node, `threads_per_node` workers each, SAGUARO_PARALLEL_LOAD_THREADS
  default 8 per node, :6854-6855);
* the experts.bin bulk load runs per layer on its workers (pinned.cu:943-1040, 8 MiB chunks);
* the runtime file tier's O_DIRECT reads are already batched through the kernel's async interface - every
  window of a batch queued with one io_submit before the first wait, per-thread contexts
  (expert_source.cpp:2874-2877, :2985; the O_DIRECT descriptors at :2495-2505, #286/#3237 - the plan's own
  first anchor, which the trace confirms exists and is threaded);
* and the only >= 16 GiB tensor in the system - the 26.8 GiB PLE n-gram table (direct_file.hpp:3) - is read
  row by row through a 16-thread O_DIRECT pool (§1.3 below), i.e. already split.

A split-read port would have nothing to split; the closest real shortfall found is recorded as open
question 3 below (a thread-count mismatch on one Linux fallback, not a split-read gap).

### 1.3 O_DIRECT in ple_reader (the separate S): DOES-NOT-APPLY / ALREADY-HAVE - no code

The plan's Why paragraph ("the PLE reader has NO O_DIRECT at all ... so cold PLE reads are buffered
single-threaded today", from up-forks §1.5 item 9) does not hold on this tree.  The audit's literal claim -
zero O_DIRECT/F_NOCACHE/fadvise hits in ple_reader.cpp - is true of that FILE and misses its delegation:

* PleReader holds a `strata::platform::DirectFile` (engines/qfn/src/ngram/ple_reader.cpp:109) and every
  table read goes through it (ple_reader.cpp:166 `file.submit`), on page-aligned 4 KiB jobs
  (ple_reader.hpp:28 PAGE = 4096; the slab from DirectFile::alloc_aligned, ple_reader.cpp:398), from a
  production caller (engines/qfn/src/kernels/ngram.cpp:235);
* DirectFile on Linux opens O_DIRECT (engines/qfn/src/platform/direct_file.cpp:313) and runs a pool of
  blocking O_DIRECT pread workers - 16 by default, SAGUARO_IO_THREADS (direct_file.cpp:264-266 the
  perf-review F-2 comment, :319-320 the pool); on macOS F_NOCACHE (:309-311), on Windows
  FILE_FLAG_NO_BUFFERING | OVERLAPPED (:166-167);
* the pool predates the up-forks audit: it came in with the engine import (git log -S "each doing blocking
  O_DIRECT preads" -> 4f780fe714, 2026-11-18), so the 12-13 audit saw it and grepped past it.

Cold PLE reads on this tree are unbuffered and 16-threaded today; there is no S to write.  (The audit's
corroboration chain - P5's row-by-row Direct reader, NightRain233's memory-aware Direct reader, Maya #1668's
prefault - describes forks of OTHER codebases; P5's "read the PLE table row by row through the Direct
reader" is literally what engines/qfn already does.)

## 2. Files changed (commit 78a5a01a52, the only code commit)

* engines/qfn/include/strata/platform/memory.hpp - prefault_writable's declaration + doc (+12).
* engines/qfn/src/platform/memory.cpp - the implementation (+40; <atomic>/<thread> includes).
* engines/qfn/src/core/pinned.cu - the switch readers, the 8 GiB floor, prefault_before_lock, the four
  wiring sites, the register_slices skip comment, register_now's `fresh` parameter (+51/-2).
* engines/qfn/include/strata/core/pinned.hpp - register_now's `fresh` parameter + doc (+5/-1).
* engines/qfn/src/platform/memory_test.cpp - the prefault cases (+79/-2).
* tools/test_repeatable_switches.py - the two new switches classified NEUTRAL (a startup page-populate knob
  --repeatable does not touch, and byte-neutral besides) (+2).
* serve/env_switches.py - REGENERATED by tools/gen_env_switch_table.py after touching the engine's reads
  (+2; the generator's --check is rc 0).
* NOTICE.md - the credit paragraph (ik_llama #3096 / 3fb19c50e710, a llama.cpp fork - MIT, Copyright (c)
  the ggml authors; ported in idea, no upstream code copied; the second half's no-counterpart stated) (+17).

Not touched: serve/qfn_engine.py and engines/qfn/serve/server.py (the generated-file rule is moot - no
server change), expert_source.cpp (the wiring lives entirely in pinned.cu), the setup (qfn_fit.py does not
write the new switch - see open question 4).

## 3. Tests run (CPU-only, one at a time) and results

The plan names no test module; per its "an off-card test where one can be written", the off-card test is
platform_memory_test's new prefault cases, and the runs below are the modules this diff touches or the
generator's own check.  No GPU, no engine run, no full suite.

1. **platform_memory_test (standalone g++ build** - `g++ -std=c++20 -Wall -Wextra -I engines/qfn/include`
   over memory.cpp + memory_test.cpp; the CMake target links the GPU runtime, which this run must not
   touch, so the two changed TUs were built directly): the new prefault cases PASS -
   `prefault_writable 4 threads -> bytes untouched (zero) / pages all resident / resident before: 0 of
   16384 pages` (a fresh 64 MiB page-aligned region: mincore shows nothing resident before, everything
   resident after - the populate the lock then finds), the 1-thread (serial) and 64-thread (more threads
   than 8 MiB chunks) paths pass the same two checks, and the null/zero no-ops do not crash.  The module's
   STANDING lock_resident check fails in this container (mlock of 256 MiB against the 8 MiB
   RLIMIT_MEMLOCK, unraisable here) - verified PRE-EXISTING by building and running HEAD's untouched
   memory.cpp+memory_test.cpp pair the same way: identical failure, identical line.  The manager's box
   (higher ulimit -l) runs the module whole.
2. **nvcc 13.1** `-std=c++20 -c engines/qfn/src/core/pinned.cu -I engines/qfn/include`: clean (a compile,
   no GPU run; the same for the changed platform TUs through the g++ build above).
3. **tools.test_repeatable_switches**: 5 tests OK (the classification holds: every switch engines/qfn/src
   reads is in REVIEW or NEUTRAL, the lists do not overlap, nothing stale).
4. **serve.test_legacy_env_warn**: 13 tests OK (with /opt/llm/saguaro/.venv/bin/python - the system python
   lacks jinja2, pre-existing), i.e. serve/env_switches.py is current with the scan.
5. **tools.test_settings_doc**: 5 tests OK (the new names are engine-side development switches, documented
   in the source per the module's own rule - they are not on ENGINE_CHECKED and serve/ and saguaro.py do
   not read them, so no docs/SETTINGS.md row is owed).
6. **tools/check_hip_compat.py**: clean (no CUDA name added to the HIP-compiled sources; the tool's own
   SyntaxWarning is pre-existing).
7. **tools/gen_env_switch_table.py --check**: rc 0 after the regeneration.

## 4. The card test owed (arms, shape, bar) - left to the manager

1. **Prefault A/B on a host whose arena takes a serial lock.**  The switch is a no-op where
   cudaHostRegister succeeds (the common Linux case: no lock, no prefault), so the arm must put the arena
   on one of the wired paths:
   - arm shape A (sliced tail): SAGUARO_ARENA_PIN_GIB=4 on a host whose arena is >= ~12 GiB (the capped
     pin leaves a tail >= 8 GiB for the mlock);
   - arm shape B (whole-arena UMA lock): SAGUARO_ARENA_PIN_GIB=none (the 153-igpu/UMA arm);
   - arms: SAGUARO_ARENA_PREFAULT=0 vs =1, optionally the width via SAGUARO_ARENA_PREFAULT_THREADS
     (1 / 8 / 32);
   - shape: cold start (fresh process, cold page cache - drop_caches or a first run), the engine's own
     startup timing (server-ready), and the arena note line, which must carry (NIT-1: this is the string the
     code actually emits, pinned.cu's prefault_before_lock - the original text omitted "before the lock")
     "; prefaulted X.X GiB on N threads before the lock (SAGUARO_ARENA_PREFAULT)" in the =1 arm - "thread"
     singular at width 1 - and nothing of the kind in the =0 arm;
   - bar: server-ready equal or better in the =1 arm (upstream's class of win: seconds off a serial
     populate), and the greedy 8/8 answers IDENTICAL across the two arms - the plan's parity gate.  The
     byte-neutral zero-write makes the identity structural; the gate is still run to confirm it.
   - **Shared-arena exclusion (added by the MEDIUM-1 fix)**: the A/B above runs WITHOUT
     --shared-expert-arena on an EXISTING backing file - a re-bound shared arena is not fresh (reserve's
     freshness out-param; pinned.cu's switch doc says so), so with SAGUARO_ARENA_PREFAULT=1 the prefault is
     a no-op there and the arm would measure nothing.  Optionally add the preservation arm instead: engine A
     fills the shared file and serves from it (pinned_shared_test's 0x5a contract), engine B starts on the
     same file with =1 - B's arena note must carry NO prefault text, and A's answers must stay correct
     throughout.
2. **Feature-off no-op check**: a default start (no new env) on any host - the arena note carries no
   prefault text and the start timing matches the base build's (the switch reads once, off, and no call
   site fires).
3. **The up-forks §9 item 5 as written** (cold-start server-ready timing before/after + the greedy 8/8 on
   the RAID0 host) still stands, with one correction for the manager's expectation: upstream's 62.7 -> 45 s
   came from BOTH halves (prefault + split reads); this tree already reads its bulk experts in parallel
   (§1.2), so the reproducible delta here is the prefault half on the serial-lock paths only - shapes A/B
   above, not the default registration-succeeds path.

## 5. Open questions

1. **Does cudaHostRegister on a FRESH arena populate serially?**  The tree's own comments contradict:
   pinned.cu:500-502 says registering untouched pages is the cheap order (pre-faulted regions are "far more
   expensive to register and may fail outright" - why the constructors register before the fill), while
   expert_source.cpp:6856-6861 says the registration walk "faults in (on its one thread) any page no reader
   has touched yet" at ~10 GB/s (SAGUARO_PARALLEL_LOAD_REGISTER_GBS's default).  If the second holds for
   the DEFAULT (register-before-fill) path, hosts without SAGUARO_PARALLEL_LOAD pay a serial populate
   inside the PinnedArena constructor that this port deliberately does not touch (prefaulting before the
   registration would fight the tree's measured discipline).  The §4.1 A/B with SAGUARO_PARALLEL_LOAD=0 vs
   =1 on a registration-succeeds host would show which comment rules; if registration is the serial cost,
   the follow-up is a prefault-then-register ordering experiment, not a wiring change here.
2. **The plan's Why paragraph overstates the gap.**  I9 was ranked first on TTFT partly on "the PLE reader
   has NO O_DIRECT at all ... buffered single-threaded today" - false on this tree since the engine import
   (§1.3).  The prefault half is real but lands on the serial-lock paths only.  The manager may want the
   up-forks ranking's I9 entry (and any future re-rank that leans on the PLE gap) corrected accordingly.
3. **A thread-count mismatch on one Linux fallback (found by the trace, not fixed - out of this plan's
   scope).**  When the unbuffered rule fires on Linux for an experts.bin pack, expert_source.cpp:6839
   computes `readers = max(threads, 16)` and :6934 tries load_experts_direct - which is Windows-only
   (pinned.hpp:181-182: "false with an empty `error` when ... off Windows") - and the :6936 fallback passes
   `threads` (6 at the engine's call site, generate.cpp:8122), not `readers`: the cold read phase runs on
   6 threads where the decision intended 16.  Likewise the GGUF load's `unbuffered` argument is a no-op on
   Linux (expert_source.cpp:6437-6438).  One-line-class changes, but behaviour changes on their own (more
   readers = a different read pattern), so they are flagged, not taken.
4. **Setup integration.**  qfn_fit.py writes SAGUARO_PARALLEL_LOAD=1 and friends (SPLIT_ENV) but not the
   new switch; whether the setup should write SAGUARO_ARENA_PREFAULT=1 for the big-pack hosts is the
   manager's call after the §4.1 A/B (the plan did not ask for it, and the switch ships opt-in).

## 6. Hygiene

One code commit (78a5a01a52, the eight files of §2, named-path `git add`, no attribution trailers) + this
report (force-added past the shared info/exclude that names REPORT-faster-cold-load.md at line 1265, the
house way).  No paths outside the worktree were read, listed or written (the source REPORT came from this
repo's own git history; the venv python is the run brief's one exception, used to run a named module).
No GPU of any kind: no CUDA/HIP test binary, no engine, no nvidia-smi; nvcc only compiled.  No sub-agents,
no questions asked.  Scratch under scratch/faster-cold-load/ (the copied source REPORT, the two standalone
test binaries, pinned.o) - gitignored, uncommitted.  The PLAN file stays uncommitted per its own header.