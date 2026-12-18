# FIX-REPORT - response to REVIEW-RESULT.md (8a439a1ce8), round 2, branch `saguaro/q1-p3-grow-path`

This is the record the run brief asked for: every finding in REVIEW-RESULT.md, and for each one **what I changed or
why not**.  This round **lands F1 - the FIX-FIRST driver**: the plan's steps 2-4, the `generate.cpp` rewiring that
runs admission and growth through `ClaimBook` + `Broker`, are now committed.  N4 and N3-residual are fixed.  M2 stays
the manager's scope call, unchanged.  No GPU was touched; the GPU work is listed for the manager at the end.

The prior round's fixes (M1 `de94731668`, N1 `0f8b6d75a0`, N2 `d35c01770d`, N3 `fe2ed44f8b`) are in the history and
unchanged; the prior FIX-REPORT (5520717704) is replaced by this file.

Commits this round, in order (each `git add` named the files, never `git add -A`; no attribution lines):

| commit | finding | what it does |
|---|---|---|
| `4b736da5f0` | **F1** | plan steps 2-4 landed: admission and growth run through the claim book + the give-way Broker |
| `5b95419a0c` | **N4** | the memory-shortfall wait's detail line rides the BWAIT's once-per-wait gate |
| `99f005d2e9` | **N3-residual** | the report header's exclude clause states the verified git mechanics |
| (this file) | M2 | the why-not record, carried unchanged (the manager's scope decision) |

---

## F1 (BLOCKING - the FIX-FIRST driver): LANDED - the plan's steps 2-4 (`4b736da5f0`)

**The finding.** REVIEW-RESULT F1: plan steps 2, 3 and 4 - admission (`slot_admit_fit` via `ClaimBook::admit` ->
`Broker::grow`, the drop loop and the expert-first give replaced by the broker's order), growth (`ClaimBook::grow` at
the step boundaries, `slot_fit` keeps only the backing call), and the claim-per-admission log line - were required
items the original coder deferred, and a required item missing or deferred is FIX-FIRST whatever the reason (VER-6).
The prior round could not land them because it believed the rewiring could not be compiled here (no toolkit).  **That
belief was wrong**: CUDA 13.1 is installed at `/usr/local/cuda` (`nvcc` present), and `generate.cpp` passes
`g++ -std=c++20 -fsyntax-only` against the real headers (baseline: `scratch/fix2-p3-grow-path/baseline_syntax.log`,
rc 0, 0 errors).  With a working compile check, the wiring is landable and is landed.

### Step 2 - admission (`slot_admit_fit`), per the plan

* **The claim.**  `ClaimBook::admit(conv, prompt, max_new, max_context)` (MEM-6: `min(max_context, prompt +
  min(max_new, answer_reserve))`), then `GrowPath::admit` grows the Broker for the claim's bytes - one `GrowTarget`
  per stage whose slot does not already hold the claim's bytes backed (the ask is `claim * kv_cell_bytes -
  session_slot_backed`, floored at 0).  The claim's `ConvId` is the slot's (`slot + 1`; one conversation per slot at
  a time; a resume re-admits and charges the difference, never a second copy; `kNoConv` stays the Broker's "none").
* **The Broker's walk.**  Free bytes first, then the compiled table's ranks 1..7 (MEM-7, D-002 - `config::
  kGiveWayOrder`, read never retyped) through the registered `Evictable`s:
  * **rank 7 (`expert_vram_cache`)**, per card: a **second** `ExpertVramEvictable` seat sized for the admission's
    give - the working minimum 0 (paul-kv-giveway-164k; RULE-context-wins-over-caches).  `evictable(k)`'s body was
    split into `make_vram_evictable(k, staging)` so both seats move the same live cells (`Give`'s lo/top, the
    residency mirror, the heat); the routine seat keeps `give_floor` exactly as it was.  The serve loop's thread uses
    one seat at a time (the Broker's walk and the routine give never run at once).
  * **ranks 2/4 (`page_cache`, `ple_rows`)**: `evict_registry().add_to(grow_broker)` - inert until the load region
    sets their figures (p3-evict-ple-pagecache's own note); the walk skips a holder that answers 0.
  * **ranks 1/3/6 (`saved_ram_copies`, `idle_vram_old`, `idle_vram_recent`)**: `HookEvictable`s over the tested
    mechanisms.  `conv_park` parks the coldest releasable conversation of one bucket of one card through
    `vram_reclaim`'s own park path - `persist_slot` first (LIFE-11's write-before-drop), `session_slot_fit(u, 1,
    true)` + `session_zero` across the stages, the return-after-give note (D-027), `BIDLE`, the settle-only
    `elastic_idle` - and answers the bytes the card's slot budget **actually** got back (the chunks' delta x the
    granularity, not an estimate).  The idle-VRAM release is guarded by the cards' quiet (exactly `vram_reclaim`'s
    guard).  Rank 1 releases through `SavedRamCopies::pick`'s coldest-clean order with the flush-first rule for the
    unsaved (LIFE-11) and the cache's own eviction otherwise.
* **The drop loop is GONE.**  The table's ranks (3)/(6) park the idle slots' conversations in the Broker's walk, in
  the table's order.  **Q7: this REVERSES today's order** - the idle conversations' VRAM now gives way **before**
  any expert does (D-002).  Recorded here for CB2's G3 resume arm to measure (`saguaro_return_after_give_total`,
  resume TTFT).
* **The expert-first give.**  Replaced by the Broker's order: the rank-7 seat above gives the expert cache to the
  working minimum **through the table**, after ranks 1-6.  `slot_fit`'s own give-to-0 call stays as the interim's
  safety net - the Broker's releases fed the budget, so its give is a no-op when the table served the ask (the
  admission is never worse off than today).  This is the one place the wiring is deliberately not a pure replacement;
  the plan names the drop loop and the expert-first give, and both are replaced in behaviour - the fit's give is the
  fallback that keeps a not-yet-served ask from regressing Paul's reads while CB2 measures.
* **`needs_pause` / `wait_vision`.**  Per the plan: BWAIT and retry for now (p3-pause-engine adds the pause).  One
  `BWAIT <slot> memory` / `BWAIT <slot> vision` (the vision loan is MEM-5's one named exception - the sharper wait),
  gated by `bwait_mem`, cleared when the fit serves it or the slot ends; the fit runs as the fallback either way.
  `kAtMaxContext` is not decided at admission - `length` stays the verdict's own end, CTX-2's only end.
* **pool_cells** (REPORT section 9's open question 2): the derived figure - the per-card slot budgets' total in
  cells (`sum(qsa_slot_budget(dev).total) / kv_cell_bytes`).  A wrong figure errs safe: too small, every step past
  the claim asks the Broker, which checks the free bytes first; too large, the fit's own backing check is the
  authority.  CB2 confirms it on cards.
* **The host target stays open** with it (the host's free figure has no engine API yet - REPORT section 9's question
  1): the device targets + the kept `ram_reclaim` loop (the plan names only the drop loop and the expert-first give)
  cover the RAM-short admission exactly as today.
* **Rank 5 (`expert_ram_tier`) is not wired**: no live `ExpertRamEvictable` is built in this tree (the class exists,
  `evict_experts.hpp`); the walk skips the rank.  Recorded for CB2, not invented here.

### Step 3 - growth (`slot_grow_or_end`), per the plan

* `ClaimBook::grow` at the step boundary: a growth inside the claim always succeeds (MEM-6 - the glue answers
  `kBacked` without a Broker call); beyond it, the **same** Broker call for the bytes the claim needs, on the first
  short stage.  A granted `kNeedsRoom` is **booked** (`book_grant`, M1's API) so the claim, `charged_cells` and
  `free_cells` stay true and `kAtMaxContext` stays reachable.
* `slot_fit` keeps only the backing call the Broker's releases feed - the plan's own words.
* The decision only **sharpens the wait's reason**: an in-flight vision loan says `BWAIT vision`, anything else
  `BWAIT memory`.  A slot the claim book does not hold (admitted outside the wiring) keeps the fit alone.

### Step 4 - the log, per the plan

* One `mem.give` line per give: the Broker's pre-existing structured line (`mem.give{from_owner, bytes, for_conv,
  rank}` on stderr).
* The claim per admission: one stderr line per admission - cells claimed / charged / pool / free, family, reserve,
  bytes per cell.  No Monitor change (OBS-1).

### Where the claim leaves

`slot_end` (every ending, kept or not - a resumed conversation re-admits and re-claims), `ram_reclaim`'s park,
`vram_reclaim`'s park, and `conv_park` - all idempotent (a slot the book does not hold is a no-op).

### Build

* `engines/qfn/CMakeLists.txt`: the `strata` target compiles `evict_ple_cache.cpp` and reads `runtime/conv/include`
  (the claim book's header; `runtime/mem/include` is directory-scoped already).
* `engines/qfn/metal/CMakeLists.txt`: the Metal `strata` target gains `evict_experts.cpp` - **a pre-existing gap**
  (it has always compiled `generate.cpp` without the expert give-way's class; disclosed here, not introduced by this
  round) - plus `evict_ple_cache.cpp` and the conv include.

### Verified (CPU only)

* `generate.cpp` `-fsyntax-only` against the **real CUDA 13.1 headers** (`g++ -std=c++20`,
  `-I/usr/local/cuda/include`): rc 0, **0 errors**, before and after the wiring
  (`scratch/fix2-p3-grow-path/baseline_syntax.log`, `step234_syntax.log`, `n4_syntax.log`).  This is a compile check,
  not a link or a run - the engine's real builds are owed to the manager below.
* `grow_path_test` - the plan's step-5 module - rebuilt fresh `g++ -std=c++20 -Wall -Wextra -Werror` (rc 0, zero
  warnings) and run rc 0: **37 checks passed**; the `mem.give{...}` lines still show one per give and the table's
  rank order intact.
* No test changed; no assertion weakened.  Feature-OFF behaviour: with the give path off the Broker holds no expert
  seat and the conversations' hooks find nothing releasable, so the walk frees nothing and the fit's fallback is
  today's path byte for byte.  No new locks (the Broker is called from the serve loop's thread only, its own
  threading rule; BWAIT rides `protocol_printf`'s lock-free write).  `serve/qfn_engine.py` / `serve/server.py`
  untouched.

### Deviations, stated plainly (for the reviewer and CB2)

1. `slot_fit`'s give-to-0 stays as a safety net (above) - behaviour is the table's order first, today's give as the
   fallback; CB2's G3 arms measure whether the fallback ever fires.
2. The `ram_reclaim` loop stays (the plan names only the drop loop and the expert-first give).
3. `pool_cells` is derived, not configured (above); CB2 confirms.
4. The host target is open (above); RAM-short admissions run as today.
5. Rank 5 unwired (above); recorded for CB2.
6. The per-bucket recency split of the park order and the exact byte accounting are CB2's G3 resume arm's check
   (REPORT section 9's question 3); the pick itself is the tested coldest-first.

---

## N4 (nit, log volume): FIXED - the wait's detail line rides the once-per-wait gate (`5b95419a0c`)

**The finding.** `slot_grow_or_end`'s "elastic slot %d waits at %lld tokens" stderr line was ungated - a held slot
is retried every settle, and the line said the same thing on every one of them (the BWAIT the server reads is gated
once-per-wait by `bwait_mem`; the diagnostic beside it was not).

**What I changed.**  The line now prints inside the same `!sl.bwait_mem` block as the BWAIT, so a wait says its
reason exactly once - the shortfall's detail (no RAM / no VRAM / the slot budget) rides the protocol line it
describes.  The `q == 2` early return's BWAIT (N1) is untouched.  Verified: `generate.cpp` syntax check rc 0, 0
errors (`scratch/fix2-p3-grow-path/n4_syntax.log`).

---

## N3-residual (nit, git mechanics): FIXED - the header states the verified mechanics (`99f005d2e9`)

**The finding.** The first correction's clause "a linked worktree's effective exclude lists FIX-REPORT.md but no
REPORT-*.md" was itself contradicted by `git check-ignore -v` rc 1.

**What I changed.**  The report header now carries the whole verified picture: the repo's `info/exclude` - the
COMMON git dir's (`/data/llm/maya/.git/info/exclude`), which a linked worktree reads too - lists `FIX-REPORT.md`
(line 43), `REPORT-*.md` AND the specific `REPORT-p3-grow-path.md` (line 1701); but both files are already
**tracked**, and ignore rules do not apply to tracked files, so `git check-ignore` without `--no-index` reports them
unignored (rc 1) while `git check-ignore --no-index` shows the pattern matches.  Nothing was force-added; both are
ordinary tracked files.  Report text only; no code touched.

---

## M2 (LOW, scope observation): NOT fixed - the manager's scope decision, carried unchanged

**The finding.** Two paths still end a RUNNING answer `vram` for memory - the YaRN-move failure (`slot_end(b,
"vram", true)` under `SAGUARO_YARN_ELASTIC`) and `end_slots_vram` when a window finds no VRAM on its stage.  Plan
step 1 and Q13 scope the fix to `slot_grow_or_end`, so this is **not a conformance miss** - but the plan's title
"memory never ends an answer" is not yet true engine-wide.

**What I changed: nothing - and why not.**  The review frames M2 as a **manager scope decision** ("a later P3 job"),
not a nit to fix here.  It is outside the plan's step-1/Q13 scope, so landing it would be scope creep beyond the
binding plan, and the two paths have semantics distinct from `slot_grow_or_end` (a YaRN-move failure and a multi-slot
end) that a blind change could get wrong.  Recorded for the manager; not landed.  (The line numbers the review cites
have moved with this round's edits; the paths themselves are unchanged.)

---

## GPU work left for the manager (never run here - the cards serve other work)

* **The engine build** with steps 2-4 (+ step 1, N1, N4): the CUDA + HIP gfx906 + Mac Metal builds of
  `generate.cpp`.  This round proved the file compiles against the real CUDA headers (`-fsyntax-only`), but only the
  toolkit builds prove it **links** - and the Metal target's new `evict_experts.cpp` seat (a pre-existing gap, above)
  is exactly the kind of thing a link proves.
* **CB2 card batch** (the plan's exit for this job), now that the wiring is landed: **GM on every host** (mangonel,
  mortar, Paul, the Mac - the `BWAIT`/heartbeat path end to end); **G1** (a normal load + short conversation, the
  happy path unchanged); **G3** - **resume**, **lone chat after a neighbour**, **decode during a 65K read** - plus
  **Q7's order change** (`saguaro_return_after_give_total`, a resume TTFT regression beyond noise go to Ken with the
  numbers).  G3 is the arm that measures the deviations above (the kept fit-give fallback, the derived
  `pool_cells`, the per-bucket split's byte accounting).
* **The live Q13 bug's proof**: a conversation that grows into a full card WAITS (`BWAIT memory`) and is answered
  when memory frees - never ended `ram`/`vram`/`length` with tokens already out.
* **`pin_budget_test`** and the engine's own ctest seats that need a GPU toolkit (unchanged from the base).
* **`serve/test_paul_kv_giveway`** (and the other `test_paul_kv_*` source-pin modules) on the manager's tree - the
  review's `test_paul_kv_giveway.py:267` anchors (`slot_fit(b, need, false, quiet, 0)` in `slot_grow_or_end`) are
  intact, but the pins guard the regions this round rewired, so they are the manager's to re-run.

## Run-brief conformance

CPU only - no GPU, no CUDA/HIP test binary, no engine started, no `nvidia-smi`; the GPU work is listed above.  Stayed
inside the worktree (relative paths only; `scratch/fix2-p3-grow-path/` for the build and logs, which is gitignored).
Ran the plan's test module (`grow_path_test`), one at a time; the `generate.cpp` syntax checks are compile checks,
not test modules.  Did not edit `serve/qfn_engine.py` (untouched) and did not hand-edit any generated file.  No
sub-agents.  No questions asked.  No `cd`/`cd ..`, no `git stash`.  Committed after each numbered step / finding,
named paths only (never `git add -A`); no Co-Authored-By / Claude-Session / Assisted-by lines.