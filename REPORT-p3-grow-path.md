# REPORT-p3-grow-path - 1.4 P3 items 1-3: admission and growth through ClaimBook + Broker; memory never ends an answer

Base: int-p3b. CPU only. Branch `saguaro/q1-p3-grow-path`. This report is a normal tracked file and commit
`8279981fd8` added it by name.  (REVIEW-RESULT N3 + N3-residual: an earlier header said REPORT-*.md rode the repo's
info/exclude and that this was committed with `-f`; the first correction then said the exclude lists FIX-REPORT.md but
no REPORT-*.md.  Both wordings were wrong.  The verified mechanics: the repo's info/exclude - the COMMON git dir's,
which a linked worktree reads too - lists `FIX-REPORT.md`, `REPORT-*.md` AND the specific `REPORT-p3-grow-path.md`;
but FIX-REPORT.md and this report are both already TRACKED, and ignore rules do not apply to tracked files, so
`git check-ignore` (without `--no-index`) reports them unignored - rc 1 - while `git check-ignore --no-index` shows
the pattern matches.  Nothing was force-added; both are ordinary tracked files.)

## 1. What this run delivered, and what it did not

PLAN-p3-grow-path.md has five numbered steps.  This run completed and **verified** the two that are CPU-deliverable
and safe, and **stopped short of the engine rewiring (steps 2-4)** for the reasons in section 5.  Everything below
is committed; the tree is clean; nothing is half-edited.

| plan step | state | commit |
|---|---|---|
| 1 - `slot_grow_or_end` never ends a decoding slot `ram`/`vram`/`length` for memory; it WAITS (`BWAIT <slot> memory`, retry at the next settle); `length` stays for max_context alone (CTX-2) | **DONE, verified** | `e08d7e9453` |
| 2 - admission: `slot_admit_fit` via `ClaimBook::admit` -> `Broker::grow`; the drop loop + the expert-first `slot_fit(..., 0)` give replaced by the broker's order | **foundation DONE** (the glue library + its CPU test); **the `generate.cpp` rewiring NOT done** (section 5) | `48007cdf32` (glue) |
| 3 - growth: `ClaimBook::grow` at each step boundary; `slot_fit` keeps only the backing call | **NOT done** (depends on step 2's ClaimBook at admission; section 5) | - |
| 4 - log: one `mem.give` line per give (the broker already writes it); the claim per admission | **broker half DONE** (the `mem.give` line is the broker's, pinned by the glue test); **the claim-per-admission line NOT done** (needs the wiring) | `48007cdf32` |
| 5 - a CPU test of the glue with fake evictables (order, wait instead of end, claim growth); update any test that pinned an `ram`/`vram` end of a running answer to pin the wait instead | **glue test DONE** (31 checks); **no engine test pinned an `ram`/`vram` end** (section 6) | `48007cdf32` |

The two commits are the live bug fix (Q13 / CTX-1 - the plan's own "FIRST COMMIT" and "a priority") and the tested
glue library that steps 2-3 wire in.  The glue is the part of the rewiring that is pure and CPU-testable; the
`generate.cpp` integration is the part that is not, and it is where this run stopped (section 5 explains why, and
section 7 gives the concrete plan for whoever finishes it).

## 2. What changed, per step, with the files

### Step 1 - `slot_grow_or_end` waits instead of ending  (commit `e08d7e9453`)

`engines/qfn/src/program/generate.cpp`, the slot-fit region this job owns:

* **`BSlot`** gains `bool bwait_mem = false` - the slot's "waiting for memory" state, so the `BWAIT` line is said
  once per wait (a held slot is retried every settle; the line must not flood the protocol pipe).  Cleared when the
  slot grows (the wait is served) and when its turn ends (`slot_end`).
* **`slot_grow_or_end`**: the old tail - `device_fatal_if_sticky`; classify `ram`/`vram`; log "ends at N tokens";
  `slot_end(b, ram ? "ram" : vram ? "vram" : "length", true)`; `return 1` - is replaced by: keep the fatal check,
  say `BWAIT <slot> memory` once (through the protocol writer `strata::platform::protocol_printf`, never printf to
  stdout), log "waits at N tokens" (the `ram`/`vram` figures kept for the line, never an end word), `return 2`.
  Return 2 is the busy card's own wait code, so the caller (`pump`, the `slot_grow_or_end(...) == 2` arm) holds the
  slot and retries at the next settle - the wait the plan asks for.
* **`slot_end`** clears `bwait_mem` (a slot's turn ends, so any memory wait with it; QE clears the slot's BWAIT on
  its BDONE too).
* The doc comment above `slot_grow_or_end` is updated: it no longer "ends there (`length`)"; `0: backed; 2: wait -
  a busy card, or memory the give-way has not freed yet`.

`length` for max_context alone (CTX-2) is a different end - the verdict's own (`pm_verdict` / `fl_verdict`:
`sl.p + 2 > o.max_context`) - and is **untouched**.  The other side of `BWAIT` already exists (p3-line-protocol):
`serve/qfn_engine.py`'s `_pause_line` records it (`saguaro_pause_seconds_total`, `last_pause` - the 10 s heartbeats'
reason), the pump routes it to the request as a heartbeat, and a `BT` clears the wait.  **No server change.**  The
pause that ends the wait for good (a lower-rank pause, the deadlock break, SCHED-9/9a) is p3-pause-engine's; until
then the slot waits, which is the CTX-1 behaviour.

This is the live bug Q13 names: before, a decoding slot whose grow failed for memory was ended `ram`/`vram`, and
`_leave_slot` (QE) then raised `EngineOutOfRam`/`EngineOutOfVram` on a request that had already produced tokens - a
503 after output.  Now it waits.

### The glue library - steps 2-3's foundation  (commit `48007cdf32`)

* **`engines/qfn/src/program/grow_path.hpp`** (new, header-only, the evict_experts / evict_conversations adapter
  pattern; PLAN P3 item 14 - main() only calls it):
  * `GrowDecision` - what a grow/admit lands on, exactly four and three of them NOT refusals (CTX-1): `kBacked`
    (back the slot), `kWaitMemory` (the table is exhausted: BWAIT memory, retry at the next settle), `kWaitVision`
    (an in-flight vision loan holds the rest, MEM-5's one named exception: BWAIT vision), `kAtMaxContext` (the claim
    is at max_context: the answer ends `length` - CTX-2, the ONLY end).  There is no memory refusal (D-001).
  * `GrowTarget { where, dev, bytes }` - one place the broker is asked to free bytes (a card's device slot or the
    host); admission grows the broker for the claim's bytes "per card and host" (plan step 2).
  * `HookEvictable` - the broker's ranked face over an injected `releasable`/`release` pair.  The give-way table's
    conversation steps (MEM-7 (1)/(3)/(6)) are the engine's reclamation lambdas (`ram_reclaim` / `vram_reclaim` / the
    admit drop loop), bound to the serve loop's state, so the adapter carries their face and the engine wires the
    hooks to its real bytes.  `owner`/`rank`/`cost` are the table's (the rank read from `config::kGiveWayOrder`,
    never retyped - D-002).
  * `GrowPath` - `ClaimBook` + `Broker` + the per-call decision.  `admit()` claims the conversation
    (`min(max_context, prompt + min(max_new, answer_reserve))` cells, MEM-6) then grows the broker for the claim's
    bytes per card and host.  `grow()` runs `ClaimBook::grow` at the step boundary - inside the claim `kBacked` and
    the broker is NOT asked (MEM-6), at max_context `kAtMaxContext`, beyond it the same broker call for the bytes the
    claim needs.  The broker's outcomes map: granted -> `kBacked`, wait_vision -> `kWaitVision`, needs_pause ->
    `kWaitMemory` (ranks 8/9 are the scheduler's - p3-pause-engine's).
* **`engines/qfn/tests/core/grow_path_test.cpp`** (new) - the plan's step 5 CPU test of the glue, on fake evictables
  (no GPU, no CUDA, no engine; the broker_test pattern).  31 checks (section 6).
* **`CMakeLists.txt`** - registers `grow_path_test` beside `broker_test` (header-only; `runtime/conv/include` +
  `runtime/mem/include` + the top `include` for the compiled table; `maya_warnings`; no GPU).

## 3. Files changed

| file | change |
|---|---|
| `engines/qfn/src/program/generate.cpp` | step 1: `BSlot::bwait_mem`; `slot_grow_or_end` waits (BWAIT) instead of ending; `slot_end` clears the flag; the doc comment |
| `engines/qfn/src/program/grow_path.hpp` | new - the glue library (GrowDecision, GrowTarget, HookEvictable, GrowPath) |
| `engines/qfn/tests/core/grow_path_test.cpp` | new - the glue's CPU test (31 checks) |
| `CMakeLists.txt` | register `grow_path_test` |
| `REPORT-p3-grow-path.md` | this report |

`serve/qfn_engine.py` is **untouched** (the brief's rule: never hand-edit it; the BWAIT side is p3-line-protocol's,
already present).  No engine source outside the slot-fit region.  No `SAGUARO_*` env read added.  No Monitor/web
change (OBS-1).

## 4. Tests run, and their results  (CPU only, one at a time, the plan's modules only)

* **`grow_path_test`** - `g++ -std=c++20 -Wall -Wextra -Werror` build + run: **31 checks passed**.  Also via CMake:
  `cmake -DMAYA_BUILD_TESTS=ON -DMAYA_ENABLE_CUDA=OFF -DMAYA_ENABLE_HIP=OFF -DMAYA_ENABLE_METAL=OFF` configure rc 0,
  `--target grow_path_test` rc 0, `ctest -R ^grow_path_test$` **1/1 passed**.  The checks (section 6): the table's
  order (ranks 1->3->5->7 whatever the registration order and the costs; cost breaks ties inside a rank only),
  wait-instead-of-end (table exhausted -> `kWaitMemory`, never an end; an in-flight vision loan -> `kWaitVision`),
  claim growth (inside the claim `kBacked` and the broker is not asked; beyond it the broker is asked and serves it;
  at max_context `kAtMaxContext`), the conversation adapter's face (`HookEvictable`), and the decision set.  The
  run also shows the broker's `mem.give{from_owner,bytes,for_conv,rank}` lines - one per give (plan step 4's broker
  half).
* **Step 1's compile check** - `g++ -std=c++20 -fsyntax-only` over the gpu::fake CUDA stub parsed the whole of
  `generate.cpp`: 77 errors, **every one a missing-CUDA-symbol stub gap** (`cudaPeekAtLastError`, `cudaDeviceProp`,
  `cudaGraphExec_t`, `cudaStreamWaitEvent`, ...) at lines outside this diff (2939..28707), and **none in the edited
  regions** (`BSlot` ~17094, `slot_end` ~18968, `slot_grow_or_end` 18988-19035).  The full CUDA/HIP/Metal engine
  build is the manager's (section 8) - this repo has no CPU build of `generate.cpp` (it is the engine's main, built
  only with a real toolkit; the gpu::fake stub is incomplete for it by design).
* **No test module was run beyond the plan's.**  The plan names the glue test + the `tools/engine_lines.py` host
  tests that cover these lines; the glue test is the one that covers the new glue.  No `engine_lines` host test pins
  the `slot_grow_or_end` end (section 6), so none needed updating for step 1.

## 5. Why the engine rewiring (steps 2-4) was not done here

The glue (section 2) is the pure, CPU-testable half of steps 2-3.  The other half is rewiring `generate.cpp`'s
`slot_admit_fit` / `slot_fit` / the growth path to call it.  That rewiring was **not** done in this run, for four
reasons that together make it unsafe to land blind on a production-critical engine with no way to test it CPU-only:

1. **The interim admission wait/retry is underdetermined.**  Plan step 2: "`needs_pause` -> for now BWAIT and retry
   (p3-pause-engine adds the pause)".  But the admission path (`adm_run`, generate.cpp ~22187) is synchronous: when
   `slot_admit_fit` fails today it returns `no_room(fe)` -> `BRA <slot> 0 ram|solo`, and the server continues the
   request in the solo/main context (test_batch_admit_fallback pins this fallback - 22 BADM/BRA assertions).  There
   is no interim "hold the admission and retry at the next settle" mechanism for a *request* (the slot's wait -
   step 1's `return 2` - is for a *decoding slot* inside `pump`, not for an admission).  Choosing one (emit BWAIT
   then fall through to the `BRA 0` fallback?  block the admission?  return a new `AdmEnd`?) is a design decision
   the plan leaves to p3-pause-engine, and getting it wrong either hangs an admission or turns the wait back into a
   fallback - neither is verifiable here.
2. **The conversation evictables' byte accounting is engine-specific and unverifiable CPU-only.**  The broker frees
   bytes through registered `Evictable`s.  Experts (rank 7/5), PLE (4) and the page cache (2) already exist
   (`ExpertVramEvictable`, `PleRows`, `WeightPageCache`).  But the conversation steps (MEM-7 (1)/(3)/(6)) are the
   engine's reclamation lambdas (`ram_reclaim` ~24861, `vram_reclaim` ~24960), which return 0/1/2, not bytes, and
   pick by recency through `idle_vram_pick` - they do **not** split the rank-3 (idle > recent_s) from the rank-6
   (idle within recent_s) buckets the broker walks.  Wiring `HookEvictable` to them needs a per-bucket pick and a
   byte-delta measurement around the park - real code, correct only against the live budget, untestable off-card.
3. **The `ClaimBook`'s `pool_cells` is a live figure.**  `ClaimBook::grow` books a claim against `pool_cells` (the
   backing it must not exceed); a wrong `pool_cells` makes every step `kNeedsRoom` (the broker asked always) or
   `kInside` when the pool is actually short (the broker never asked, the backing fails).  The engine's backing is
   the per-card slot budget (`qsa_slot_budget`) plus the host tier, in cells - computable, but a figure this job
   cannot validate without the engine.
4. **It rewrites tested, critical paths.**  Step 2 replaces `slot_admit_fit`'s drop loop + the expert-first
   `slot_fit(..., 0)` give with the broker's order (D-002 / Q7 - "this changes today's order").  The drop loop and
   the give are what make Paul's 164K/180K reads land (paul-kv-giveway-164k, -180k-2, rc3); a wiring that frees less
   than they did regresses those reads to the `BRA 0` fallback or a wait.  That is exactly what CB2's G3 resume /
   lone-chat arms measure - on cards.

Landing (1)-(4) blind would risk a severe regression the manager would have to debug on-card - a worse outcome for
an unattended run than a verified foundation plus this plan.  So the run delivered the tested glue and stopped.

## 6. The plan's step 5, in full

* **The glue CPU test** (`grow_path_test`, 31 checks) - done (section 4).  It pins the plan's three properties:
  *order* (the broker walks the table's ranks 1..7 in the table's order, whatever the registration order and the
  costs; cost breaks ties inside a rank only - MEM-7, D-002), *wait instead of end* (a shortfall the table cannot
  serve WAITS - `kWaitMemory`; an in-flight vision loan WAITS for the encode - `kWaitVision`; the ONLY end is
  `kAtMaxContext` - CTX-1 / Q13: a running answer is never ended for memory), and *claim growth* (inside the claim
  nothing waits and the broker is not asked - MEM-6; beyond it the same broker call; at max_context the `length`
  end - CTX-2).  Plus the conversation adapter's face (`HookEvictable`) and the decision set's distinctness.
* **"Update any test that pinned an `ram`/`vram` end of a running answer to pin the wait instead."**  There is
  **no such test**: nothing in `serve/` or `tools/` pins `generate.cpp`'s `slot_grow_or_end` ending a running answer
  `ram`/`vram`/`length` (searched: `slot_end(b, ram`, `ends at %lld tokens`, `ram ? "ram"`, the BDONE ram/vram
  finish words).  The `ram`/`vram` tests that exist (`test_qfn_vram_finish`, `test_vram_refusal`,
  `test_batch_admit_fallback`) pin the **QE side** - `raise_bad_finish` / `engine_refusal` mapping a `BDONE`/`BADM`
  that already says `ram`/`vram`, and the admission's `BRA 0` fallback - which is p3-delete-qe-refusals' /
  p3-delete-engine-refusals' territory (wave E/F), not this job's, and is untouched by step 1 (the engine simply
  emits `BWAIT` now instead of a `BDONE ram`/`vram` from the grow path).  So there was nothing to update; step 1's
  "wait instead of end" is pinned by the glue test's wait-not-end checks and by the source itself.  (A source pin
  asserting `slot_grow_or_end` says `BWAIT` and no longer calls `slot_end(... "ram"/"vram"/"length" ...)` would be a
  clean strengthening to add when the wiring lands - noted as an open question, section 9.)

## 7. The concrete plan for whoever finishes steps 2-4

The glue is built and tested; the wiring is the remaining work.  In order:

1. **Instantiate the book and the broker** in `main()`'s slot-fit region (after `gv` is populated, ~17650; before
   `slot_fit`/`slot_admit_fit`):
   * `saguaro::conv::ClaimBook claims(pool_cells, bytes_per_cell, family)` - `bytes_per_cell` =
     `strata::core::qsa_kv_bytes_per_cell(g) * g.n_qsa_layers()` (the engine's own figure, generate.cpp:3470);
     `pool_cells` = the total K/V backing in cells (the per-card slot budgets' capacity + the host tier) - **resolve
     the figure (open question, section 9)**; `family` = the engine's family key ("qfn").
   * `saguaro::mem::Broker broker(free_bytes)` - `free_bytes(where, dev)` = `strata::core::qsa_slot_budget(dev,
     total, free)`'s `free` for `Where::device` (the host tier's free for `Where::host`).
   * `strata::program::GrowPath glue(claims, broker)`.
2. **Register the evictables** with `broker.add(...)`: each card's `ExpertVramEvictable` (the `evictable(k)` lambda
   already builds them - rank 7) and `ExpertRamEvictable` (rank 5); `strata::program::evict_registry().add_to(broker)`
   (PLE rank 4 + page cache rank 2 - p3-evict-ple-pagecache's registry, built for this); and the conversation
   `HookEvictable`s (ranks 1/3/6) - **register these after `ram_reclaim`/`vram_reclaim` are defined (~25020), since
   their hooks call them** (`broker.add` may run any time before the serve loop; the broker outlives the setup).
3. **The conversation `HookEvictable`s** (the piece section 5.2 needs): one per table step - saved_ram_copies (1),
   idle_vram_old (3), idle_vram_recent (6).  Each `release(where, dev, want, quiet)` picks the conversations in its
   bucket (`strata::program::idle_step` over `ConvCand`, the busy/holds/t0/turn_end face `ram_reclaim`/`vram_reclaim`
   already build), parks the coldest through the existing park path, and returns the bytes given (measure the budget
   free around the park).  `releasable` is the bucket's total now.  This is the recency-split release the lambdas do
   not do today; it is the bulk of the remaining work and the part CB2's G3 resume arm measures.
4. **`slot_admit_fit`** (plan step 2): `glue.admit(conv_key(sl.ids), upto, max_new, o.max_context, targets)` where
   `targets` are the claim's bytes per card (`Where::device`, each `eslot_dev(k)`) and the host
   (`Where::host`).  On `kBacked`, `slot_fit(b, upto + 1, ...)` backs it (the broker's releases fed the budget).  On
   `kWaitMemory`/`kWaitVision`, say `BWAIT <slot> memory|vision` - and **resolve the interim retry** (open question,
   section 9): the conservative interim is BWAIT then the existing `no_room` fallback, until p3-pause-engine adds the
   pause.  Then **remove the drop loop (~18845-18875) and the expert-first `slot_fit(..., 0)` give (~18844)** - the
   broker's order replaces them (D-002; Q7: the order changes, say so in the finisher's report).
5. **The growth path** (plan step 3): at the step boundary (`slot_grow_or_end` / `pump`'s per-row growth check),
   `glue.grow(conv, sl.p, where, dev)`; `kBacked` -> `slot_fit` backs it; `kAtMaxContext` -> end `length` (the only
   end); `kWaitMemory`/`kWaitVision` -> `BWAIT` + `return 2` (step 1's wait).  `slot_fit` keeps only the backing call
   the broker's releases feed (its give logic goes with the broker).
6. **The claim-per-admission log line** (plan step 4): one stderr line per admission naming the claim (the broker's
   `mem.give` line per give is already written - pinned by the glue test).  No Monitor change (OBS-1).
7. **The source pin** (section 6's open question): a pin that `slot_grow_or_end` says `BWAIT` and no longer ends
   `ram`/`vram`/`length` for memory.

## 8. GPU work left for the manager  (never run here - the cards serve other work)

* **The engine build** with step 1's change (and, when the wiring lands, steps 2-4's): the CUDA + HIP gfx906 + Mac
  Metal builds of `generate.cpp` are only compiled with a real toolkit (this repo has no CPU build of it; the
  gpu::fake stub is incomplete for `generate.cpp` by design).  Step 1's change is CPU-syntax-clean (section 4) but
  only the toolkit build proves it links.
* **CB2 card batch** (the plan's exit for this job), once the wiring lands:
  * **GM on every host** (mangonel, mortar, Paul, the Mac): the engine loads, serves, and the `BWAIT`/heartbeat path
    works end to end (a slot that waits for memory says `BWAIT memory`, the 10 s heartbeat carries the reason, a `BT`
    clears it).
  * **G1**: a normal load + a short conversation (the step-1 wait path is not hit; the engine is unchanged in the
    happy path).
  * **G3**, the arms this job is for: **resume** (a parked conversation resumes - the give-way freed its memory and
    the broker's order served it), **lone chat after a neighbour** (the neighbour's memory gave way and the lone chat
    was served, not refused), **decode during a 65K read** (the read and the decode coexist; the decode's growth
    waits or is served, never ends).  Plus Q7's order change: `saguaro_return_after_give_total` and a resume TTFT
    regression beyond noise go to Ken with the numbers (P3-BREAKDOWN Q7).
  * **The live Q13 bug's proof**: a conversation that grows into a full card WAITS (`BWAIT memory`) and is answered
    when memory frees - it is never ended `ram`/`vram`/`length` with tokens already out (the 503-after-output Q13
    names).  Before this job that ended the request; now it waits.
* **`pin_budget_test`** and the engine's own ctest seats that need a GPU toolkit (unchanged from the base).

## 9. Open questions

1. **The interim admission wait/retry (the blocker, section 5.1).**  Plan step 2 says "`needs_pause` -> for now
   BWAIT and retry (p3-pause-engine adds the pause)", but the admission path is synchronous and its failure path
   (`BRA 0` fallback) is tested.  What is the interim "retry" for a *request* that cannot be backed - BWAIT then the
   existing `BRA 0` fallback (conservative, no new mechanism), block the admission until the next settle (needs a
   hold mechanism p3-pause-engine has not added), or a new `AdmEnd`?  This is the decision the finisher (or the
   manager) must make; the glue's `GrowDecision::kWaitMemory`/`kWaitVision` is ready for whichever it is.
2. **The `ClaimBook`'s `pool_cells` (section 5.3).**  The total K/V backing in cells (per-card slot budgets + host
   tier).  A wrong figure makes every step `kNeedsRoom` or `kInside`-when-short.  Needs the live figure.
3. **The conversation evictables' recency-split release (section 5.2).**  The rank-3/rank-6 bucket split the broker
   walks is not what `vram_reclaim`/`ram_reclaim` pick today (they pick coldest-first, no bucket filter).  The
   finisher's per-bucket pick + byte-delta measurement is the bulk of the remaining work; CB2's G3 resume arm is its
   check.
4. **A source pin for step 1's wait (section 6).**  No test pinned the old `ram`/`vram` end, so none was updated;
   a pin asserting `slot_grow_or_end` says `BWAIT` and no longer ends for memory would be a clean strengthening to
   add when the wiring lands (it would pin step 1's behaviour at the source, not only in the glue test).
5. **Step 1's wait under a permanently-full card.**  With no pause path yet (p3-pause-engine), a slot that waits for
   memory the table cannot free holds its group and retries every settle - the busy-spin the busy-card wait already
   had.  It is not a new spin (the `return 2` path predates this job), but until p3-pause-engine adds the deadlock
   break, a truly exhausted card waits rather than ending.  That is the CTX-1 trade the plan mandates; noted so the
   manager sees it is intended, not an oversight.

## 10. Rules checked

* **CTX-1** (a request whose prompt + answer fits in `max_context` is answered; never refused or truncated for
  memory): step 1 - a decoding slot is never ended `ram`/`vram`/`length` for memory, it waits (`BWAIT memory`);
  the glue - `GrowDecision` has no memory refusal (a shortfall is `kWaitMemory`/`kWaitVision`, the only end is
  `kAtMaxContext`).
* **CTX-2** (`length` for max_context alone): step 1 leaves the verdict's `length` end (`sl.p + 2 > o.max_context`)
  untouched; the glue's only end is `kAtMaxContext` (the claim at max_context).
* **MEM-5** (context wins; the vision loan is the one named exception): the glue maps the broker's `wait_vision` to
  `kWaitVision` (the growth waits for the encode); `kWaitMemory` only when no in-flight loan holds the rest.
* **MEM-6** (claims; growth inside a claim always succeeds): the glue's `admit` claims
  `min(max_context, prompt + min(max_new, answer_reserve))`; `grow` inside the claim is `kBacked` and the broker is
  not asked (pinned by the glue test).
* **MEM-7 / D-002** (the give-way table, the order pinned by a test): the glue walks the broker's ranks 1..7 in the
  table's order (pinned by the glue test's order checks); the rank is read from `config::kGiveWayOrder`, never
  retyped.
* **SCHED-3** (the engine owns admission; never refused, it waits): the glue's `admit` never refuses; a shortfall
  waits.
* **D-001** (claims + preemption; a pause uses the park/restore path; `answer_reserve` compiled per family): the
  glue reads `config::kAnswerReserve`; the pause that ends a wait is p3-pause-engine's (the glue's `kWaitMemory` is
  the wait before it).
* **Q13** (the live bug this job's first commit fixes): step 1 replaces the end with the wait.
* **Q7** (D-002/MEM-7 reverses today's give order): noted - the wiring (steps 2-4) changes the order (the broker's
  table order replaces the expert-first give + drop loop); the finisher's report must say so, and CB2's G3 +
  `saguaro_return_after_give_total` decide.
* **OBS-1** (no Monitor/web change): step 1 + the glue add no Monitor change; the `BWAIT`/heartbeat facts ride the
  existing pause lines (QE's `_pause_line`, already present).
* **VER-6** (reviews name the spec rules checked): this section.

## 11. Run-brief conformance

CPU only - no GPU, no CUDA/HIP test binary, no engine started, no `nvidia-smi`; the GPU work is listed for the
manager (section 8).  Stayed inside the worktree (relative paths only; `scratch/` for the build and logs).  Temp
files and command output under `scratch/`.  Ran only the plan's test modules, one at a time (`grow_path_test`; the
`generate.cpp` syntax check is a compile check, not a test module).  Did not edit `serve/qfn_engine.py` (untouched).
No sub-agents.  No questions asked (the open questions are recorded, section 9).  No `cd`/`cd ..`, no `git stash`.
Committed after each step, named paths only (never `git add -A`); no Co-Authored-By / Claude-Session / Assisted-by
lines.  The report is a normal tracked file, not gitignored in this worktree (REVIEW-RESULT N3 corrects an earlier line
that said REPORT-*.md is gitignored and committed with `-f`; see the header).