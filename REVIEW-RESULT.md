VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT p3-vision-loan-engine - the vision loan as a Broker loan; growth waits during an encode

Scope: `git diff 90e6c055921b4fa4e485f9c1a789ec3f406d2f1b..HEAD` - 4 commits (`09123f3729` step 1, `3a7434e500`
step 2, `1fe7c1b761` step 4, `7b9b11b6be` the report), 5 files, +602/-0 (numstat: purely additive):
`engines/qfn/include/strata/program/vlen_loan.hpp` (new, 152), `engines/qfn/src/program/generate.cpp` (+144),
`engines/qfn/src/program/vlen_loan_test.cpp` (new, 216), `engines/qfn/CMakeLists.txt` (+9),
REPORT-p3-vision-loan-engine.md (81) - reviewed against PLAN-p3-vision-loan-engine.md and
REPORT-p3-vision-loan-engine.md. Step 3 needed no code (the planner wiring is pre-existing; verified below).
No blocking findings, no major findings. The nits are one latent shift-overflow in the new glue (benign in
practice, one-line close) and two report-accuracy items; the observations carry the report's own disclosures
and the by-design consequences the log readers should know.

## Findings (by severity)

Blocking: none. Major: none.

### Minor

- **M1 (low, latent UB in the new glue)** - `engines/qfn/include/strata/program/vlen_loan.hpp:67`:
  `excess_b = mib << 20;` - a `mib` in `(INT64_MAX >> 20, INT64_MAX]` passes the `ERANGE` guard at line 66
  (the test pins rejection of past-int64 numbers, `vlen_loan_test.cpp:161`) but the signed left shift then
  overflows (UB; in practice wraps). Reachability is nil from a real server (an overrun is a measured MiB
  figure) and the harm is bounded even then: `vover_absorb` clamps a negative to 0
  (`generate.cpp:18497`), so the worst case is a no-op absorption plus one log line - no crash, no hang, no
  memory unsafety. A one-line clamp (drop a `mib` above `INT64_MAX >> 20`) closes it. Non-blocking.

### Nits

- **N1 (report accuracy)** - REPORT lines 29, 39, 49 (and step 4's commit message) say `vlen_loan_test` has
  "56 checks"; the test at HEAD carries 54 `check()` calls (54 ran, 0 FAIL, rc 0 - re-run by this review). The
  test itself is sound and specific; only the count is off by two.
- **N2 (report mechanics)** - REPORT line 42 says the report "is on the repo's `info/exclude` for
  `REPORT-*.md` ... committed with `-f`". `git check-ignore -v` matches no exclude rule for
  REPORT-p3-vision-loan-engine.md (the file is tracked; a plain named-path add would have sufficed). The
  plan file and `ref/` are indeed on the shared exclude (the exclude names the plan explicitly), so the
  tracking state is as described - only the report's own file's mechanics are mis-stated. Same kind as the
  p3-grow-path review's N3; harmless.

### Observations (by design or disclosed; no action needed on this branch)

- **O1** - The wait is bounded at 120 s and the fit retries once (`generate.cpp:18988`, `19016`): an encode
  that outlasts the bound refuses the admission as today, and a loan left in flight (a server that never sends
  the VRECLAIM) would make every fit-failing admission wait up to 120 s until the next VLEND/VRECLAIM closes
  it. The report discloses the single-retry aspect (its open question 1); the plan says "seconds", the 120 s
  bound is this branch's choice - the manager's call whether to ride out the take-back too.
- **O2** - A long wait inside `slot_admit_fit` trips the stall detector's one naming line on its way out
  (`generate.cpp:608-617`, the phase marker at `18918`) when slots were decoding: "saguaro batch: stall ~N ms:
  admission's slot fit". That is the detector working as designed (PLAN-no-hard-stalls names the operation
  that held the loop); log readers should expect it after a vision wait. It never changes a token.
- **O3** - The wait loop's `grow()` probe walks the table as a side effect (`generate.cpp:18993` ->
  `broker.hpp:104`): it can release expert-cache bytes - the same `ExpertVramEvictable` the wire word's give
  path uses, to the same staging floor (`evict_experts.cpp:298-310`) - feeding the budget the retry reads,
  and every real give gets its `mem.give` line (MEM-7's one-line-per-give holds). The test pins that a wait
  with nothing releasable gives nothing (`vlen_loan_test.cpp:106`).
- **O4** - `vover_b`/`vover_cmd` pairing under two VOVERs between two polls: the consumer's
  exchange-then-load (`generate.cpp:18504-18507`) can pair the flag with the newer bytes, so one VOVER can be
  absorbed twice and another lost once. The same shape as the pre-existing VLEND `vlen_extra_b`/`vlen_cmd`
  pattern (review 4's precedent); the server sends one VOVER per encode and the five poll points are frequent,
  so the window is narrow. Non-blocking.
- **O5** - The shortfall price is a heuristic (`generate.cpp:18984-18987`): `slot_backed_cells` (the fewest
  cells the slot's sessions back across the cards, `generate.cpp:18908-18916` - more defensive than the
  function's own pre-existing deref at `19021`) x `qsa_kv_bytes_per_cell` x `n_qsa_layers`, the codebase's
  per-cell K/V bytes convention (`generate.cpp:3472`, `13508`). An overpriced shortfall degrades to
  `needs_pause` -> refuse as today (a wait that would have helped is not offered); an underpriced one waits,
  then refuses. Both directions land on today's behaviour; the Broker's pinned semantics decide
  (`broker.hpp:109-114`: wait_vision only when the in-flight loans cover `short_by`).
- **O6** - The loan and the probe are always CUDA0 (`eslot_dev(0)`, `generate.cpp:17552`) per the plan; a
  multi-card admission whose shortfall sits on another card may wait for a CUDA0 encode that does not release
  it, then refuse as today. Safe direction; the plan scopes the loan to CUDA0.
- **O7** - `reclaim()` calls the borrower's `Evictable::release` first (`broker.hpp:150-155`); no
  `Owner::vision` evictable is registered on `vbroker` (only the expert cache's, `generate.cpp:18471`), so the
  borrower release is a no-op - correct here: the borrower is the external vision process and its "release" is
  the VRECLAIM wire word itself.
- **O8** - The report's open questions 2-6 are carried as the manager's / later branches' calls: the solo
  `--kv-grow` path keeps today's refusal (no BWAIT slot exists for it); a partial-cover loan is `needs_pause`
  per the Broker's pinned semantics; the Ledger beside the Broker is not wired (the free-bytes source is the
  card-truth `cudaMemGetInfo`, `generate.cpp:17937-17943` - p3-grow-path's); the two `vision.loan_overrun`
  lines share an event name with different fields (the server's detection record vs the engine's absorption
  record - the plan names the engine's one line); the wait counter is per-run. All disclosed, none blocking.

## Feature OFF: behaviour unchanged (byte-identical paths)

The diff is purely additive (5 files, +602/-0, zero deletions). Every new path is gated on a wire word
arriving: the reader's VOVER branch fires only on a `VOVER`-prefixed line (`generate.cpp:16265`);
`vover_consume` is a no-op unless the reader set the flag (the exchange returns 0,
`generate.cpp:18505`); the wait block needs `vloan.out()`, i.e. a VLEND first (`generate.cpp:18983`);
`vbroker.add`/`vloan.begin` run only on a VLEND (`generate.cpp:18471-18473`) and `vloan.end()` only on a
VRECLAIM (`18482`); constructing `vbroker`/`vloan` has no side effect (the Broker stores the free-bytes
lambda, `vlen_loan.hpp:96`; `VisionLoan` stores a reference). With neither wire word ever sent: no new
`cudaMemGetInfo` call (the lambda is asked only by `grow`/`external_pressure`), no new line on either stream,
no state change - byte-identical behaviour. The wire words' own steps (the floor raise, the give, the
`VRECLAIMED` line, the take-back) are untouched - the hunks add only the loan bookkeeping around them
(read hunk by hunk). A malformed VLEND (cmd 3) and the give-off `ERR` arms return before any loan call
(`generate.cpp:18449-18458`), and a zero-byte VLEND lends nothing (`vlen_loan.hpp:104-109` ->
`broker.hpp:121-123`, tested at `vlen_loan_test.cpp:142`). `serve/`, `runtime/`, `src/` and every other build
file: 0-line diff (numstat).

## Locks, threads, stdout interleaving

- No new locks, and no nested acquire anywhere in the new code: the wait loop takes none (`vlen_consume` is
  atomics + `protocol_printf` only, `generate.cpp:18446-18489`; the Broker has no internal lock,
  `broker.hpp:13-14`), and no caller of `slot_admit_fit` holds `in_mu` (checked at the admission site
  `generate.cpp:22295`). The stdin reader only sets atomics and notifies (`generate.cpp:16265-16278`), so the
  120 s wait never blocks it - it keeps draining stdin (lines queue; the lend/reclaim/VOVER atomics set
  regardless), and the serve thread holds no mutex the reader needs while waiting.
- ARCH 2.1/5.3's one-thread rule is kept: every `vbroker`/`vloan` call site is on the serve thread
  (`generate.cpp:18471-18482`, `18498-18500`, `18983-19016`; `vover_consume` at the five serve-thread poll
  points `20170`, `23948`, `24841`, `25181`, `27947` plus the defensive stray branch `25335-25340`), and the
  stdin reader only sets atomics - the report's claim, verified call-site by call-site.
- Stdout: the new protocol lines (`INFO saguaro_wait_vision_total`, `generate.cpp:19001`; `BWAIT <slot>
  vision`, `19008`) go through `protocol_printf` - one `write(2)` per call, no lock needed, a line arrives
  whole from any thread (`protocol_out.hpp:7-13`, `87-125`) - and the single writer is the serve thread; the
  reader's notes and the engine's `vision.loan_overrun` line stay on stderr (`generate.cpp:16270-16275`,
  `18499-18501`). No line can interleave mid-line.
- The server side of both lines is the pre-existing generic machinery, verified by reading: `BWAIT` is a slot
  line (`serve/qfn_engine.py:712`, `717`) recorded by `_pause_line` (`1955-1962` - "vision" is one of
  ARCH 1.2's named reasons, `713-717`), fed to `/metrics`' pause state and the 10 s heartbeats, cleared when
  the slot's answer ends (`1516-1520`); the repeated 1 Hz `BWAIT` re-records but re-says only on a reason
  change (`1959`), so no log spam. `INFO key=value` joins the engine's facts through the generic parser
  (`1423-1431`) and never falls into a request's token stream.

## Generated file

`serve/qfn_engine.py`: 0-line diff - no server change was needed and none was made (the two lines above ride
existing parsers). `engines/qfn/serve/server.py` and `tools/saguaro/extract_qfn_engine.py`: untouched.

## Tests

- The new test exercises the glue over a real `Broker` with fake evictables and a fake free-bytes source (the
  `runtime/mem/tests/broker_test.cpp` pattern the test header names): the exact `mem.give` lines (rank 3 first
  `for_conv=none`, rank 7 second partly), the exact `vision.loan_overrun` shape, the `wait_vision` /
  `needs_pause` / `granted` outcomes with their `short_by`/`granted` figures, the counter, the
  second-VLEND-closes-the-first loan, the zero-byte VLEND, and every malformed `VOVER` form (never answered).
  The assertions are specific - none weakened. No existing test changed: the diff adds one file;
  `vlen_pause_test.cpp` and `vlen_preempt_test.cpp` are untouched, and nothing turned from answered to
  refused (the binding rule of the brief - no test regressed).
- Plan item 4's wording "with a fake broker": the test uses a real `Broker` with fake free bytes and fake
  evictables - a stronger reading of the same intent (the glue's lend/reclaim semantics exercised on CPU, no
  GPU, no engine), and the three named behaviours are all covered: wait during an encode (block 2), release
  after (block 3), the VOVER path (blocks 5a/5b).
- Re-run by this review - the plan's three modules only, one at a time, CPU-only, from `scratch/build-vlen`
  (cmake reported every target already built against HEAD's sources): `vlen_loan_test` 54 checks OK, rc 0
  (the report says 56 - nit N1); `vlen_pause_test` 18 checks OK, rc 0; `vlen_preempt_test` OK, rc 0. Outputs
  under `scratch/vlen_loan_review.out`, `scratch/vlen_pause_review.out`, `scratch/vlen_preempt_review.out`.
- The engine wiring itself (`generate.cpp`) is not unit-testable on CPU; the coder's record is a host
  `-fsyntax-only` rc 0 with no new warning (`scratch/syn_warn.txt`, `scratch/syn_warn2.txt`: the only warning
  is the pre-existing `p2p_ok` at `generate.cpp:12839`, verified). This review verified by reading that every
  symbol the new code uses exists with the right shape: `kNoConv` (`types.hpp:26`), `Owner::vision`
  (`types.hpp:33`), `GrowOutcome::wait_vision` (`broker.hpp:52`), the Broker API
  (`broker.hpp:77-173`), `VisionLoan`'s use of `note_quiet`/`reclaim`/`loan_in_flight`/`external_pressure`
  against the Broker's semantics (`broker.hpp:135-173`), and the per-cell K/V bytes convention
  (`generate.cpp:3472`, `13508`). The GPU work is owed to the manager and listed in the report's section 5
  (the engine's CUDA/HIP/Metal builds, the CB2 picture-during-a-growing-conversation integration run, the
  three ctest targets for CI).

## Plan conformance

The plan names no PLAN-UPDATE and no RCA as binding (none exists for this plan). The brief's
`plans/arch-next/SPEC-saguaro.md` path is absent from this worktree; `ref/` carries the spec (untracked, the
shared exclude), as prior reviews recorded.

| # | item (PLAN-p3-vision-loan-engine.md) | state |
|---|---|---|
| 1 | VLEND / VRECLAIM keep their wire words; inside, `Broker::lend({experts_vram -> vision, CUDA0, bytes})` - bytes from rank 7 (expert VRAM cache) - and `reclaim` at the encode's end; while the loan is out it is not reclaimable; a K/V growth needing those bytes gets `wait_vision` -> `BWAIT <slot> vision`, counted `saguaro_wait_vision_total` (INFO counter; no Monitor change) | done (`09123f3729`) - `loan_words` (`vlen_loan.hpp:38-50`: lender `Owner::experts`, borrower `Owner::vision`, `Where::device`, `QuietPoint::encode_end`, name "vision"); the rank-7 source is the registered `ExpertVramEvictable` (`generate.cpp:18471`, `evict_experts.cpp:69`); CUDA0 via `eslot_dev(0)` (`generate.cpp:17552`); the wait loop + counter + heartbeats (`generate.cpp:18983-19017`, INFO `19001`, BWAIT `19008`); the server side is the existing generic parsers (above) - no Monitor change |
| 2 | `VOVER <mib>` from the server absorbed via the broker's table in order (like foreign pressure); one `vision.loan_overrun` log line | done (`3a7434e500`) - `parse_vover` (`vlen_loan.hpp:57-71`), `VisionLoan::vover` -> `Broker::external_pressure` (`vlen_loan.hpp:132-134`, `broker.hpp:170-173` - the table's ranks 1..7 in order), `vover_absorb` + the one line (`generate.cpp:18496-18502`), the reader (`16265-16278`), the five poll points + the stray branch (`25335-25340`); fire-and-forget: a malformed line is dropped with a note, never answered |
| 3 | The planner counts the loan peak in `must(d)` (`--vision-loan-mib`, p3-plan-at-load); between encodes the bytes belong to the expert cache (no loan) | done - no code needed on this branch, verified first-hand: the flag parses at `generate.cpp:3837-3845` into `d.vision_loan_bytes` (`3476`) and `must(d)` counts it on card 0 (`planner.hpp:240`, `313`; the unified pool too at `240`); "no loan between encodes" is structural from item 1 (`end()` reclaims; `grow()` never counts or gives a reclaimed loan - `broker.hpp:246-253`) and pinned by the test's block 3 ("no loan between encodes (D-031)", the growth granted after, the cache's bytes, one `mem.give` line) |
| 4 | Tests: a CPU test of the lend/reclaim glue (wait during encode, release after, VOVER path); the existing vlen_pause / vlen_preempt tests still pass | done (`1fe7c1b761`) - `vlen_loan_test.cpp` (54 checks, re-run OK) + its CMake seat (`engines/qfn/CMakeLists.txt:2332-2339`, inside `SAGUARO_BUILD_TESTS`, the same include crossing `evict_conversations_test` uses at `2377-2378`); `vlen_pause_test` / `vlen_preempt_test` re-run OK, their sources untouched |
| 5 | "Run ONLY: those tests" | done - the coder's record (REPORT section 3) is exactly the three named modules plus a configure and a host syntax check; this review re-ran the same three only, one at a time, CPU-only |
| 6 | REPORT-p3-vision-loan-engine.md with "Rules checked" (MEM-5 exception, MEM-12, MEM-13, D-031) | done (`7b9b11b6be`) - section 4 covers those four plus MEM-7, MEM-9, D-026, ARCH 1.2/2.3/5.3/5.8 and Q12; sections 5-6 carry the GPU work for the manager and the open questions |

Every numbered item is done; none was skipped or pushed to a later run. The report's own deviations (the
check count, the exclude mechanics - N1/N2) are tracking/wording items only, disclosed above.

Rules checked: MEM-5, MEM-7, MEM-9, MEM-12, MEM-13 (ref/SPEC-saguaro.md - the plan's "arch-next/SPEC-saguaro.md"
is this file in this worktree); D-026, D-031 (ref/DECISIONS.md); ARCH 1.2 (the BWAIT line,
ref/ARCH-saguaro.md:148), 2.1, 2.3, 5.3, 5.8 (ref/ARCH-saguaro.md:659-677); P3-BREAKDOWN Q12
(ref/P3-BREAKDOWN.md:37) - the plan's refs; VER-6/R24 for the review itself.

tools/review_lint.py OK (run on this file).

REVIEW-RESULT.md the only file written and committed (named-path add, never `git add -A`; the int-p3b record it
replaces lives in git history at `90e6c05592`); no code edited; no GPU, no engine, no nvidia-smi (the three
tests are CPU-only, run one at a time from `scratch/build-vlen`); relative paths only; no `cd`/`cd ..`, no
`git stash`, no `pkill -f`/`pgrep -f`; no path outside the worktree read, listed or written; scratch/ for this
review's diff dump, the test outputs and the lint; no sub-agents; no questions asked; no Co-Authored-By /
Claude-Session / Assisted-by lines.