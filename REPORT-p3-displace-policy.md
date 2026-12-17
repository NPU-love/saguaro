# p3-displace-policy - REPORT

**1.4 P3 item 4's policy half** (`PLAN-p3-displace-policy.md`; `ref/PLAN-migration.md` P3 item 4):
displacement by base rank, the 30 s grace, the deadlock break (SPEC SCHED-9, SCHED-9a, SCHED-5
"base rank after admission", LIFE-8/9; ARCH 5.4; D-030, D-032).  Both plan deliverables landed, one
commit each: the policy header `b7a4373dfe`, the CPU test + its CMake registration `2d6fafc005`.
CPU-only: no GPU, no CUDA/HIP binary, no engine, no `nvidia-smi`; `engines/` and `serve/` untouched
(the plan's own "Don't").  New `runtime/` library home on this branch (P3-BREAKDOWN Q3's ledger-lib
pattern: header-only + a CPU test from the first commit), reading the compiled tuning table's
`kResumeGraceS` and `kDefaultRank` (P3-BREAKDOWN's "reads kResumeGraceS, kDefaultRank").

## What changed

- **`runtime/sched/include/saguaro/sched/displace.hpp`** (new, 176 lines) - namespace
  `saguaro::sched`, header-only, no dependencies beyond the standard library and
  `saguaro/config/tuning_table_generated.hpp`:
  - `ConvState` - the plan's input list per active conversation: id, BASE rank (default
    `config::kDefaultRank`), `admitted_at`, `resumed_at` (negative = never resumed), the growing and
    blocked flags, and the bytes held per device/host (a span; `held_total()` sums them).  A paused
    or parked conversation is not in the caller's table until it resumes (LIFE-8/9), so every row is
    running - the candidates for MEM-7 step (8) are "running conversations" (SCHED-9).
  - `DisplaceInput` - the conversation table, the grower, whether the broker's table is exhausted,
    and the caller's clock (`now`, so a CPU test can drive the grace).
  - `pick_victim()` (MEM-7 step 8, SCHED-9) - the victim's id or `nullopt`: strictly LOWER base rank
    only; lowest rank first, then the most recently admitted (deterministic higher-id tie-break on
    equal rank AND equal `admitted_at`); a conversation within `config::kResumeGraceS` of its resume
    is skipped (never resumed = no grace; exactly at the grace = eligible); the grower itself is
    never a victim.
  - `deadlock_break()` (MEM-7 step 9, SCHED-9a, D-030) - the event or `nullopt`, firing exactly when
    every grower is blocked, they share ONE base rank, the whole give-way table is exhausted, and
    there are at least TWO such growers (see the open questions for the two-grows rule).  The MOST
    RECENTLY admitted grower of that rank pauses; the event carries the plan's fields
    `sched.deadlock_break{paused, paused_bytes, waiting, waiting_bytes}` with both conversations'
    held bytes summed (D-030: "logged as a deadlock break with both conversations' sizes").
  - The effective (aged) rank is NOT an input (D-032/rv-Q3): aging is admission order only;
    displacement compares base ranks.  The header says so where the rules live.
- **`runtime/sched/tests/displace_test.cpp`** (new, 551 lines) - 60 checks, standalone `main()` in
  the house shape (`tests/host_ram_test.cpp`'s check-counter pattern), CPU only.  Details below.
- **`CMakeLists.txt`** - `displace_test` registered under `MAYA_BUILD_TESTS` beside the other CPU
  policy tests (`runtime/sched/include` + `include` on the path, `maya_warnings`), the registration
  shape the sibling P2 runtime tests use.
- **`REPORT-p3-displace-policy.md`** - this report, force-added past the shared `info/exclude` that
  names `REPORT-*.md`, the house way.

`engines/`, `serve/`, `setup.py`, `saguaro.py` and every build file beyond the one registration
above are untouched.  `PLAN-p3-displace-policy.md` and `ref/` stay untracked (the shared exclude);
`scratch/` is gitignored (the builds, the logs and the mutation checks live there).

## The two decisions

**`pick_victim`** is SCHED-9's rule as code: idle conversations have already gone (MEM-7 (1)-(7) -
the caller consults this only once the table reports itself exhausted; `deadlock_break` checks that
flag itself), so what remains is "running conversations of strictly LOWER base rank: lowest first,
then the most recently admitted.  Never an equal or higher base rank".  The 30 s grace is D-032's
anti-thrash: a conversation that resumed less than `kResumeGraceS` ago is skipped, whatever its
rank - the grace beats the rank order, and skipping one candidate never blocks the pick of another.
A displaced conversation resumes at the front of its rank with its state intact (LIFE-9) - the
caller's park/restore path; the library returns the id and the sizes for the one log line
("who, whom, bytes, pause").

**`deadlock_break`** is SCHED-9a: when every growing conversation is blocked, they share one rank
and the whole give-way table is exhausted, the most recently admitted one of that rank pauses.  The
event's `waiting` is the grower the broker passed when that grower is not the one paused, and
otherwise the earliest-admitted grower besides it - the one that runs to completion first (FIFO
within the rank, SCHED-10) and unblocks the paused one.  The break does not apply the resume grace:
SCHED-9a names "the most recently admitted one of that rank" with no exception, and the plan writes
the grace rule for the victim pick only (open question 1).

P3 runs everything at rank 5 (`config::kDefaultRank`), so in production `pick_victim` never fires -
no strictly lower rank exists - and the engine sees only the break (PLAN-migration item 4: "inert
until P5 brings ranks").  The rank cases are decided and tested here anyway, per the plan.

## The test

60 checks in five groups:

- **The compiled table** (4): the grace is the table's 30 s, the default rank is the table's 5, a
  fresh `ConvState` sits at the default rank; `held_total` sums the per-device/host bytes.
- **`pick_victim`** (15): lower-rank-only (equal never, higher never, the grower never its own
  victim, no grower in the table = no victim); order (the lowest rank first even when admitted
  later, within a rank the most recently admitted, the id tie-break deterministic); grace (resumed
  10 s ago skipped, exactly 30 s eligible (the boundary at `kResumeGraceS`), 31 s eligible,
  never resumed = no grace, the grace skips without blocking the pick, in-grace beats the rank
  order).
- **`deadlock_break`'s conditions** (17): the firing case pins all four event fields (paused = the
  most recently admitted, the bytes = the held sums over two-entry device/host arrays); the
  refusals - not every grower blocked, ranks differ, table not exhausted, a lone grower, nobody
  growing; a non-grower beside the growers changes nothing; the passed grower being the one paused
  falls `waiting` to the earliest-admitted other; three growers take the newest.
- **P3's shape** (4): everything at rank 5 - `pick_victim` never fires for any grower, the break
  does.
- **The termination property** (4 simulations, 20 checks), ARCH 5.4's "why this terminates" as
  simulations of the broker's growth loop around the library:
  - G=1, parallel=2, unforced: the pool (150) fits one 100-cell claim but not two; both grow to 80,
    both block, the break pauses the newest, the survivor finishes alone inside the
    lone-conversation-valid plan; one break, the paused one resumes at the front of its rank.
  - The same with a FORCED shortfall (pool = 100 = the FORCED guarantee, one conversation): both
    finish - SCHED-9a's pinned test ("two equal-rank conversations growing into a FORCED config
    both finish").
  - The repeated breaks: parallel=3 and parallel=4 on a FORCED-shortfall pool that cannot hold two
    claims - the breaks fire newest-first (two breaks, then three) until the lone survivor fits, and
    the paused ones resume at the front of their rank in admission order, each resumed share fitting
    the room again (LIFE-9).
  - Every simulation asserts termination within an iteration bound (a deadlock with no break fails
    the run) and that EVERY lone finisher fits the lone plan, not just the first.  The simulation
    models the give-way table as always exhausted (the pool is the whole memory) and grows in
    10-cell slices admission-order round-robin; the library decides who pauses and nothing else.

## Tests run and their results

All CPU-only, no GPU, no engine.  Per the plan, only the module the plan names was run - `ctest -R`
pinned to it - one at a time:

| command | result |
|---|---|
| `g++ -std=c++20 -Wall -Wextra -Werror -O1` build + run of `displace_test` | **60 checks passed** |
| `cmake -B scratch/p3-displace/build -DMAYA_BUILD_TESTS=ON` (configure) | exit 0 (48 s; CXX only, no CUDA at configure) |
| `cmake --build ... --target displace_test` | exit 0, no warnings (`maya_warnings`: -Wall -Wextra) |
| `ctest --test-dir ... -R ^displace_test$` | **1/1 passed** (0.00 s) |
| ASan+UBSan build + run of the same module | **60 checks passed** (no threads, so no TSan run) |
| four mutations in `scratch/p3-displace/mut/` (no tracked file touched) | all four caught: equal ranks allowed as victims; the break pausing the earliest instead of the newest grower; the grace boundary flipped to `<=`; a lone grower broken |

## Rules checked

- **SCHED-5 (base rank after admission)**: displacement compares BASE ranks only - the effective
  (aged) rank is not an input anywhere in the header (D-032/rv-Q3: "aging affects admission order
  only; once admitted a request is at its BASE rank for displacement"); the aged rank's absence is
  pinned by the input shape itself (`ConvState` carries `base_rank` and nothing aged).
- **SCHED-9 (displacement)**: strictly LOWER base rank only, lowest first then the most recently
  admitted, never equal or higher, the 30 s anti-thrash grace after a resume (the boundary pinned:
  exactly `kResumeGraceS` = eligible), one victim per pick, the grower never its own victim; the
  pause itself is LIFE-8's (the caller's park path - the library returns the id and the sizes for
  the one log line "who, whom, bytes, pause").
- **SCHED-9a (equal-rank deadlock break)**: fires exactly when every grower is blocked, they share
  one rank and the whole give-way table is exhausted; the most recently admitted grower of that
  rank pauses, state and heartbeats kept by the caller's pause path, resuming at the front of its
  rank (LIFE-9); logged as `sched.deadlock_break{paused, paused_bytes, waiting, waiting_bytes}` with
  both conversations' sizes; the pinned test (two equal-rank conversations growing into a FORCED
  config both finish) is one of the four simulations.
- **SCHED-10 bound (no starvation)**: within a rank FIFO - the victim order pauses the MOST
  recently admitted of the lowest rank first (the oldest, closest to completion, keeps running),
  the break pauses the newest grower (the least progress lost), and the simulations pin the resume
  order at the front of the rank in admission order; a displaced conversation is never displaced
  again inside its grace.  The admission-wait bound itself (aging) is the admission side's (D-032:
  admission order only) - nothing here ages or admits.
- **D-030 (the break's decision)**: the most recently admitted grower of the shared rank pauses,
  only after the whole give-way table is exhausted (the function refuses while the table is not);
  both conversations' sizes ride in the event; the two-grows requirement is this implementation's
  reading of the termination argument (open question 2).
- **D-032 (base rank, the grace)**: base ranks compared, never the aged ones; the ~30 s decoding
  grace after a resume skips the victim pick; no whole-answer immunity (a rank-9 conversation is a
  victim to nobody, a rank-1 one to everybody below it - the pick is by rank alone).
- **The plan's own rules**: the input list exactly as written (id, BASE rank, admitted_at,
  resumed_at, bytes held per device/host, growing and blocked flags, the grower, the table's
  exhaustion); the event fields exactly as ARCH 5.4 names them; "P3 runs everything at rank 5, so
  the engine sees only the break; the rank cases are still tested here" - both halves pinned; run
  ONLY `displace_test`; `engines/` and `serve/` untouched; no GPU.

## GPU tests left to the manager

**None owed.**  This branch adds one header-only CPU library and one CPU test; no engine, server,
setup or GPU code changed, nothing was built with CUDA/HIP, and no card was touched.  `displace_test`
is pure host code over hand-built tables; the CMake registration adds it to the CI build matrix like
the other CPU policy tests.  (For the record: the g++ and cmake runs above are host compiles - no
device code anywhere in the branch.)

## Open questions

1. **The resume grace does not gate the deadlock break.**  SCHED-9a names "the most recently
   admitted one of that rank" with no exception, and the plan writes the grace rule for
   `pick_victim` only - so a just-resumed grower in an equal-rank deadlock is still the one that
   pauses.  If anti-thrash (D-032's "~30 s of decoding before it can be displaced again") is meant
   to cover the break too, the fix is one condition in `deadlock_break` plus a test; flagging in
   case the manager reads SCHED-9a differently.
2. **The break requires at least TWO blocked same-rank growers.**  The spec's wording ("when EVERY
   growing conversation is blocked") could be read to include a single grower, but pausing a lone
   grower frees nothing for anyone and cannot terminate - ARCH 5.4's argument needs a lone
   conversation left RUNNING ("A lone conversation always fits a valid plan"; "Under FORCED the
   break repeats until one grower fits").  A single blocked grower is therefore the broker's wait
   path (SCHED-11 heartbeats), not a break.  Recorded in the header where the rule lives.
3. **The event's `waiting` when the passed grower IS the one paused.**  SCHED-9a only says "both
   conversations' sizes"; the implementation names the earliest-admitted grower besides the paused
   one (the one that finishes first, FIFO within the rank).  A naming choice, deterministic and
   tested; changeable without touching the firing conditions.
4. **`pick_victim` does not itself check `table_exhausted`.**  SCHED-9's order ("idle conversations
   go first ... THEN running conversations") and D-032's "only after the whole give-way table" are
   the caller's: the broker consults `pick_victim` once the table reports itself exhausted
   (`deadlock_break` checks the flag itself).  p3-broker-lib / p3-pause-engine must wire that
   order; the header says so where the two decisions live.
5. **The equal-rank-equal-admitted_at tie-break (higher id) is this implementation's** - the spec
   does not name it; it is deterministic and pinned by a test.
6. **The tuning header's inertness pin does not scan `runtime/`.**  `tools/test_gen_tuning_table.py`'s
   `test_nothing_reads_the_header_yet` walks `src/`, `engines/`, `serve/`, `tools/`, `include/` -
   so this branch's include of the compiled table does not trip it, and no allowlist update was
   needed here.  P3-BREAKDOWN Q19 assigns the allowlist update to p3-claims-lib ("runtime/
   {mem,conv,sched}"); if that job extends the scan to `runtime/`, the allowlist must name
   `runtime/sched` too.  Flagging for the manager so the pin does not fail on the first integration
   build.
7. **The simulations model growth, they do not replace the engine's growth path.**  The real path
   grows claims in `answer_reserve` steps with the backing grown ahead (ARCH 5.4), and the broker's
   table is the real one; the test's 10-cell round-robin slices over an always-exhausted table
   isolate the two policy functions, which is what the plan asks of this job.  The L1 scenarios on
   `gpu::fake` (p3-l1-scenarios) drive the libraries with the real broker shape.