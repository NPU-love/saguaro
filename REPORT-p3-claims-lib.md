# REPORT-p3-claims-lib - 1.4 P3 item 1 (claims) + item 14: the conversation claim book as a library

Branch `saguaro/q1-p3-claims-lib`, base p2-tuning-gen (fc5c105a5e). Plan: PLAN-p3-claims-lib.md; refs in ref/
(SPEC-saguaro.md, ARCH-saguaro.md, PLAN-migration.md, DECISIONS.md, P3-BREAKDOWN.md, the P2 reports).
Goal (SPEC MEM-6, CTX-1, CTX-2, SCHED-3; ARCH 5.4; D-001; ARCH 0's library rule): a pure, header-only claim
book that P3's grow path calls. Done: all three plan steps, each committed; the plan's two test modules run,
green. No GPU touched - no GPU code, no engine, no nvidia-smi; nothing card-side is owed by this job.

## Steps and commits

1. **8dcecee632 - the library**: new `runtime/conv/include/saguaro/conv/claims.hpp`, namespace `saguaro::conv`
   (the plan's item 1):
   - `ClaimBook(pool_cells, bytes_per_cell, family)` - the pool's capacity in cells, the bytes-per-cell the
     broker works in, and the family whose compiled `answer_reserve` the book grows by. `answer_reserve` comes
     only from `config::kAnswerReserve` (include/saguaro/config/tuning_table_generated.hpp) through
     `answer_reserve_cells(family)` - never a setting (D-001); an unknown family throws `std::invalid_argument`
     (a wiring error, not a memory outcome). **Deviation, recorded**: the plan writes the constructor as
     `ClaimBook(pool_cells_or_bytes, bytes_per_cell)`; the family is a third argument because the book grows by
     the family's reserve (`grow`) while the plan pins `admit`'s four arguments - there is no other place for it
     to come from. `pool_cells_or_bytes` is read as "the pool, in cells" with `bytes_per_cell` for conversion.
   - `admit(conv, prompt, max_new, max_context)` -> the claim
     `min(max_context, prompt + min(max_new, answer_reserve))` cells (MEM-6, ARCH 5.4). It never exceeds
     max_context and never refuses: when the pool cannot back the claim the engine queues (SCHED-3: "never
     refused, it waits"); the book only books. Charged once (MEM-6): re-admitting a conv key (resume,
     continuation) replaces the claim and charges the difference, never a second copy.
   - `grow(conv, pos)` -> exactly three outcomes and no refusal (the plan's pin, D-001): `kInside` when
     `pos < claim` - growth inside a claim always succeeds (MEM-6), even on an oversubscribed pool;
     `kNeedsRoom{bytes}` when pos reaches the claim and the pool cannot back the `answer_reserve` step -
     the broker's job over MEM-7's table; `kAtMaxContext` when the claim is at max_context - the answer ends
     `length` (CTX-2, the ONLY end). Growth is by `answer_reserve`, capped at max_context, and a grow the pool
     cannot back never succeeds.
   - `release(conv)` on IDLE/PAUSED (SCHED-3): the claim's cells return in full; idempotent.
   - `context_too_long(prompt, max_context)` = `prompt + 1 > max_context` (CTX-2): the only size refusal in
     the system (ERR-1's 400); the engine asks it before admit.
   - Bookkeeping views for the engine's logs and /metrics (OBS-1 keeps them off the page): `charged_cells`,
     `charged_bytes`, `free_cells`, `pool_cells`, `reserve`, `family`, `admitted`, `claim_of`.
   - Header-only and pure (ARCH 0; P3-BREAKDOWN Q3's ledger-lib pattern). Compiled through a scratch TU with
     `g++ -std=c++20 -Wall -Wextra` clean. Nothing reads it yet: p3-grow-path (wave C) wires it.
2. **c8d003567b - the tests + CMake registration** (the plan's item 2): new
   `runtime/conv/tests/claims_test.cpp`, registered as `claims_test` in the root CMakeLists.txt under
   `MAYA_BUILD_TESTS`, with a `saguaro_conv_claims` INTERFACE library after `maya_artifact`.
   **Recorded decision**: the plan says "CMake registration beside mem_ledger_test" - the P2 ledger library
   (`runtime/mem`) is not on this base (it merges with the P2 integration, int-14b; P3-BREAKDOWN Q3/Q4), so
   claims_test is registered at the end of the test block with a comment naming mem_ledger_test as its future
   neighbour. The manager may want to move the line when runtime/mem lands.
   The plan's property list, over random prompt/max_new/max_context sequences (500 trials x 200 ops, fixed
   seed 20261216, `std::mt19937_64`): claim never exceeds max_context (at admit and after every op); growth
   inside a claim always succeeds (checked even on a pool smaller than the claim - SCHED-3 queues, it does not
   refuse); sum of claims == charged cells and charged bytes == charged cells * bytes_per_cell (after every
   op); release returns all (charged 0, free == pool at each trial's end); `at_max_context` only at
   max_context. Plus the targeted edges: the claim formula exactly; `answer_reserve` per family for all eight
   of ARCH 17's families with the table as the only way in; `context_too_long`'s boundary; grow/claim_of on
   an unadmitted conversation throw; constructor validation (pool >= 0, bytes_per_cell > 0); a backed grow
   grows by `answer_reserve` capped at max_context; `needs_room` carries whole bytes and only appears when the
   pool truly cannot back the step, and the same grow succeeds once the room is back - no refusal ever
   happened. And the plan's "No refusal for memory exists in this API: there is no 'refuse' outcome (pin it
   with a test)": `outcome_name()`'s switch over `GrowOutcome` is exhaustive with no default, so `-Wswitch`
   fails the build the day a fourth enumerator appears; `static_assert`s pin the three values.
3. **8afa581778 - the pin gives way to P3** (the plan's item 3, its own commit citing P3 as Q19 scheduled):
   `tools/test_gen_tuning_table.py`'s `test_nothing_reads_the_header_yet` now scans `runtime/` too and allows
   `runtime/{mem,conv,sched}` - P3's three runtime libraries, named with their reader each: runtime/conv
   (claims over `kAnswerReserve` - this branch), runtime/mem (the broker over `kGiveWayOrder`, p3-broker-lib),
   runtime/sched (displace over `kResumeGraceS`/`kDefaultRank`, p3-displace-policy). The allowlist is a path
   check (the exact dir or below it); the generator, this test and the header itself stay allowed; every other
   check in the module - the give-way order pin, the constants' pins, --check/render/banner - is untouched.
   The bite was checked both ways by mutation (scratch probes, no tracked file touched): a probe header under
   `include/` naming the table fails the test; the same probe under `runtime/mem` passes.

## Tests run and their results

Run ONLY the two modules the plan names, one at a time, CPU only:

- **claims_test** (new): built two ways, both green.
  - CMake (the registration's own proof): `cmake -S . -B scratch/p3-claims-lib/build -DMAYA_BUILD_TESTS=ON`
    configure clean; `cmake --build ... --target claims_test` clean;
    `ctest --test-dir scratch/p3-claims-lib/build -R "^claims_test$"` - 100% passed, 1 test, 0.05 s.
  - Direct: `g++ -std=c++20 -Wall -Wextra -Werror -O1 -I include -I runtime/conv/include` -
    `claims_test: 3965462 checks OK`.
  - Mutation (scratch only): a `kRefused` enumerator added to a scratch copy of the header fails the test's
    compile - `error: enumeration value 'kRefused' not handled in switch [-Werror=switch]` - the no-refusal
    pin bites at build time.
- **tools/test_gen_tuning_table.py** (after the pin update):
  `TMPDIR=scratch /opt/llm/saguaro/.venv/bin/python -m unittest tools.test_gen_tuning_table -v` -
  **Ran 17 tests in 0.212s, OK**.

## Rules checked

- **MEM-6** (claims): the claim is exactly `min(max_context, prompt + min(max_new, answer_reserve))` cells;
  it grows by `answer_reserve` as the answer runs on; growth inside a claim always succeeds (`kInside` for
  every `pos < claim`, even oversubscribed); a conversation is charged once - keyed by `conv`, re-admits
  replace and charge the difference. Pinned by the formula test, the inside-growth test and the charged-once
  test, plus the property run's per-op sum invariant.
- **CTX-1** (never refused or truncated for memory): no refusal exists anywhere in the API - `grow`'s only
  outcomes are inside / needs_room / at_max_context, admission never refuses (SCHED-3: the engine waits), and
  the plan's pin is in place: the exhaustive switch fails the build on a fourth (refusal) enumerator. The
  mutation check proves the pin bites.
- **CTX-2** (the only size refusal; the only end): `context_too_long(prompt, max_context)` = `prompt + 1 >
  max_context` is the system's only size refusal (boundary pinned both sides); `kAtMaxContext` is returned
  only when the claim is at max_context (property run + targeted growth test), where the answer ends `length`;
  no claim ever exceeds max_context (property run, after every op).
- **SCHED-3** (admission, rows): the book is admission's bookkeeping - the claim fits-or-queues decision is
  the engine's (the book never refuses, it books); release is defined on IDLE/PAUSED, the two states where a
  conversation's row and claim leave together; the claim is charged to the conversation key from admission to
  release.
- **D-001** (claims + preemption): `answer_reserve` 32K cells compiled per family from
  `config::kAnswerReserve` - never a setting, the table is the only way in (`answer_reserve_cells` throws on
  an unknown family); "never refuse within max_context" holds by construction and by pin; the plan's
  "no memory-refusal path" test exists (the exhaustive-outcome pin).
- **ARCH 0 library rule / PLAN P3 item 14** (new code lands as libraries; `main()` only calls them):
  header-only `runtime/conv` library, `saguaro::conv`, its own CPU test from the first commit (the
  ledger-lib pattern, P3-BREAKDOWN Q3), an INTERFACE CMake target (`saguaro_conv_claims`) the grow path will
  link; nothing is written into any `main()`, and no engine, serve or generate.cpp file is touched.
- **ARCH 5.4** (the claim's shape): the claim is bookkeeping; growth beyond the claim is `needs_room{bytes}`
  - the broker's job over the give-way table (p3-grow-path wires `ClaimBook` + `Broker::grow`); pause and the
  deadlock break stay out of this library, as the plan scopes them.
- Plan's own rules: only the two named test modules run; no new `SAGUARO_*` env; engines/, serve/,
  generate.cpp untouched; no test weakened - the pin's update is the allowlist Q19 scheduled, checked by
  mutation in both directions; scratch/ for every temp file; named-path commits, no `git add -A`, no
  `git stash`; relative paths only; no attribution lines.

## GPU work left for the manager

None owed. No GPU code, no CUDA/HIP binary, no engine started, no nvidia-smi - the library is pure
bookkeeping over integers and its tests are CPU-only. The card-side proof of claims arrives with p3-grow-path
and the L1 scenarios (P3-BREAKDOWN waves C/F), which are other jobs.

## Open questions

1. **The constructor's shape** (recorded above): the plan's `ClaimBook(pool_cells_or_bytes, bytes_per_cell)`
   versus the family argument the design needs. If the manager prefers family out of the constructor, the
   alternative is an `answer_reserve_cells` argument - weaker against "never a setting", since a caller could
   pass any number. The family argument keeps the table the only way in; flag it if Ken wants it otherwise.
2. **claims_test's CMake seat**: registered at the end of the `MAYA_BUILD_TESTS` block, not literally "beside
   mem_ledger_test", which does not exist on this base (the P2 ledger library merges with int-14b). The
   registration's comment says so; the manager should confirm the seat after the P2 integration merge.
3. **The generated header's banner** still says "Nothing reads it yet" - true of the engines (which is what
   the banner and the pin are about), but `runtime/conv/claims.hpp` now reads the table. The banner text
   lives in the generator's render data; changing it is a generator edit outside this plan's scope, left for
   the manager to schedule (one line in tools/gen_tuning_table.py, then regenerate).
4. **needs_room's units**: bytes (`need_cells * bytes_per_cell`), matching the broker's byte-level give-way
   (MEM-7). p3-grow-path must convert back to cells when it calls `Broker::grow`; noted here so the wave-C
   agent does not read the field as cells.
5. PLAN-p3-claims-lib.md and ref/ stay untracked (the house way); scratch/ is gitignored; this report is
   force-added past the shared info/exclude that names REPORT-*.md, as REPORT-p2-tuning-gen.md was.