# FIX-REPORT - response to REVIEW-RESULT.md on branch `saguaro/q1-p3-grow-path`

This is the record the run brief asked for: every finding in REVIEW-RESULT.md, and for each one **what I changed or
why not**.  The review's verdict is FIX-FIRST, driven by the single blocking conformance finding (F1 - the plan's
steps 2-4 were not done).  This run fixed everything that is safe and CPU-verifiable here (M1, N1, N2, N3 - four
commits, each named-path) and documents, with reasons, the two findings that are **not** landed blind (F1's engine
rewiring and M2).  No GPU was touched; the GPU work is listed for the manager at the end.

Commits, in order (each `git add` named the files, never `git add -A`; no attribution lines):

| commit | finding | what it does |
|---|---|---|
| `de94731668` | **M1** | the book-after-grant API: a `kNeedsRoom` growth the broker serves is now booked in the ClaimBook |
| `0f8b6d75a0` | **N1** | `slot_grow_or_end`'s `q == 2` early return says `BWAIT memory` too |
| `d35c01770d` | **N2** | the glue test actually pins the cost tie-break inside a rank (by the bytes each holder gave) |
| `fe2ed44f8b` | **N3** | the report's house-mechanics claim corrected (it is a tracked file, not a gitignored one) |
| (this file) | F1, M2 | the why-not record for the two findings not landed blind, + the GPU work owed |

---

## F1 (BLOCKING - the FIX-FIRST driver): the plan's steps 2-4 (the `generate.cpp` rewiring) are NOT landed here

**The finding.** REVIEW-RESULT F1: plan steps 2, 3 and 4 - admission (`slot_admit_fit` via `ClaimBook::admit` ->
`Broker::grow`, the drop loop and the expert-first `slot_fit(..., 0)` give replaced by the broker's order), growth
(`ClaimBook::grow` at the step boundaries, `slot_fit` keeps only the backing call), and the claim-per-admission log
line - are required items the original coder deferred (REPORT section 1's table, section 5), and a required item
missing or deferred is FIX-FIRST whatever the reason (VER-6).  The review is explicit that the deferral reasons are
"honest and code-supported," that REPORT section 7 is "a concrete, sound plan for the finisher," and that **"the call
is the manager's: finish the wiring here, or re-scope the plan explicitly."**

**What I changed: nothing in the rewiring - and why not.**  I did **not** land steps 2-4.  This is the "why not," and
it is a deliberate engineering call, not an omission:

1. **The rewiring cannot be compiled in this environment.**  There is no CUDA/HIP/Metal toolkit here (no `nvcc`, no
   `hipcc`), and `generate.cpp` is the engine's main - REPORT section 4 records that "this repo has no CPU build of
   `generate.cpp` (it is the engine's main, built only with a real toolkit; the gpu::fake stub is incomplete for it by
   design)," and the CPU CMake configure (`-DMAYA_ENABLE_CUDA=OFF -DMAYA_ENABLE_HIP=OFF -DMAYA_ENABLE_METAL=OFF`)
   does not build it (it is absent from the configure's `compile_commands.json`).  The most that is possible here is
   the stub-based `-fsyntax-only` check, which is incomplete for this file by design.  Landing a rewiring of the
   production admission/growth paths that cannot even be compiled - let alone run - is not a change I can stand
   behind unattended.

2. **It rewrites tested, critical paths and changes their order, with no CPU-only way to check.**  Step 2 replaces
   `slot_admit_fit`'s drop loop and the expert-first `slot_fit(..., 0)` give with the broker's order (D-002; Q7:
   "this changes today's order").  Those are exactly what make Paul's 164K/180K reads land (`test_paul_kv_giveway`,
   `test_paul_kv_rc3`, `test_paul_kv_180k_2`, and the on-card CB2 G3 arms).  Both the coder (REPORT section 5.4) and
   the reviewer record that a wiring which frees less than they did regresses those reads to the `BRA 0` fallback or
   a wait, and that CB2's G3 resume / lone-chat arms measure it - on cards.  I am forbidden from GPU work and have no
   toolkit, so I cannot verify the rewiring compiles, let alone that it does not regress the reads.

3. **The reviewer and the coder both say landing it blind is the worse outcome for an unattended run.**  REPORT
   section 5: "Landing (1)-(4) blind would risk a severe regression the manager would have to debug on-card - a worse
   outcome for an unattended run than a verified foundation plus this plan."  The review agrees (the deferral reasons
   are "honest and code-supported"; "the call is the manager's").  The run brief's own constraint - "build GPU code,
   run CPU-only tests, and leave GPU tests to the manager" - assumes the code at least compiles; here it cannot be
   compiled, so the rewiring is not landable in this environment at all.

4. **The task's FIX-REPORT format provides for exactly this.**  The brief names the deliverable "FIX-REPORT.md
   (finding -> what you changed **or why not**)."  F1 is the finding whose honest answer is "why not," for the reasons
   above.

**What I did instead - the safe, CPU-verifiable half of the finisher's work.**  Of the rewiring's pieces, the one that
is pure, CPU-testable and prescribed by the review is **M1** (the glue's bookkeeping gap - see below), and I fixed it
(`de94731668`).  That is the foundation the finisher wires in; it is now correct, so the finisher does not inherit the
stale-claim defect silently.  The rest of the rewiring (instantiating the book/broker in `main()`, registering the
evictables, the conversation `HookEvictable`s' per-bucket recency-split release, the `slot_admit_fit` / growth
rewiring, the claim-per-admission line) is engine code that only a real toolkit can compile and only CB2's card batch
can verify; REPORT section 7 is the concrete, sound plan for it, and I add nothing to contradict it.

**The path forward (the manager's call, as the review frames it).**  Either (a) finish steps 2-4 on this branch where
a toolkit is available, following REPORT section 7 (with M1 now landed), then run CB2; or (b) re-scope the plan
explicitly.  CB2 - the plan's exit - cannot run until the wiring lands, exactly as the review and REPORT section 8
state.

---

## M1 (MEDIUM, latent in the unwired glue): FIXED - the book-after-grant API

**The finding.** `GrowPath::grow`'s `kNeedsRoom` path asked the broker and returned `kBacked`, but the grown claim was
never booked in the `ClaimBook`: `ClaimBook::grow` does not book on `kNeedsRoom` (pinned by `claims_test` "a
needs_room step does not move the claim") and `ClaimBook` had no book-after-grant API.  For a wired conversation that
hits `kNeedsRoom`: `charged_cells()`/`free_cells()` stay stale forever, the claim never grows, and the glue's
`kAtMaxContext` becomes unreachable for it - masked at runtime by the engine's own `length` verdict and the broker's
free-bytes guard, but the bookkeeping is wrong and other conversations' admission maths read an inflated free pool.
The review named the fix: "a book-after-grant API on ClaimBook, or the engine re-admitting with updated figures, or
pool accounting moved wholly to the broker," and flagged it "so the finisher does not inherit it silently."

**What I changed (`de94731668`).**  The review's first option, the least invasive:

* `runtime/conv/include/saguaro/conv/claims.hpp` - `ClaimBook` gains **`book_grant(conv)`**: it grows the claim by
  `answer_reserve` capped at `max_context` - exactly the step `grow()` would have booked had the pool shown room -
  charging `charged_cells_` and returning the new claim; idempotent at `max_context`; throws on an unadmitted
  conversation, like `grow()`.  It does **not** re-check `pool_cells`: the pool capacity was the Broker's call and the
  Broker granted, so the bytes are backed.  (`pool_cells` itself is the live figure the plan leaves open - REPORT
  section 9's open question 2 - and a wrong one is that problem, not this.)  `grow()` itself is **untouched** - it
  still answers `kNeedsRoom` without moving the claim - so `claims_test`'s "a needs_room step does not move the
  claim" pin stands; `book_grant` is purely additive.
* `engines/qfn/src/program/grow_path.hpp` - `GrowPath::grow`'s `kNeedsRoom` path now books on a **granted** outcome
  (`claims_.book_grant(conv)`) and only then returns `kBacked`; a `wait_vision`/`needs_pause` books nothing (the claim
  stays put until the bytes are really there).  The `admit` path is unchanged - `ClaimBook::admit` already books the
  initial claim unconditionally, so only `grow()` had the gap.
* `engines/qfn/tests/core/grow_path_test.cpp` - new `test_claim_growth_books_after_grant`: a small pool forces
  `kNeedsRoom`, the broker grants, and the test pins the three things that were broken - `claim_of` growing to
  `max_context`, `charged_cells` reflecting the booked growth, and `kAtMaxContext` reachable on the next step.  (The
  review noted the glue test "does not pin post-grant claim state"; it now does.)  The existing
  `test_claim_growth_beyond` now exercises the book path too and its assertions still hold.

**Verified.** `grow_path_test` rebuilt fresh `g++ -std=c++20 -Wall -Wextra -Werror` (rc 0, zero warnings) and run rc 0
- **37 checks passed** (31 at the review, +5 this test's, +1 N2's below).  `claims_test` (the header I touched)
  rebuilt and run rc 0 - **3,965,462 property checks OK**, no regression.

---

## M2 (LOW, scope observation): NOT fixed - the manager's scope decision, as the review states

**The finding.** Two paths still end a RUNNING answer `vram` for memory - the YaRN-move failure
(`generate.cpp:19287`, `slot_end(b, "vram", true)` under `SAGUARO_YARN_ELASTIC`) and `end_slots_vram` when a window
finds no VRAM on its stage (`generate.cpp:19952-19963`, `slot_end(b, "vram", false)`).  Plan step 1 and Q13 scope the
fix to `slot_grow_or_end`, so this is **not a conformance miss** - but the plan's title "memory never ends an answer"
is not yet true engine-wide, and the Q13 503-after-output class can still occur through these two.  The review: "The
manager should decide whether a later P3 job covers them."

**What I changed: nothing - and why not.**  The review explicitly frames M2 as a **manager scope decision** ("a later
P3 job"), not a nit to fix here.  Fixing it means rewiring two more engine paths (`slot_end(b, "vram", ...)` under
`SAGUARO_YARN_ELASTIC`, and the multi-slot `end_slots_vram`) - the same class of production-engine change as F1, which
cannot be compiled or tested in this environment (no toolkit, no CPU build), and the two paths have semantics
distinct from `slot_grow_or_end` (a YaRN-move failure and a multi-slot end) that a blind change could get wrong.  It
is outside the plan's step-1/Q13 scope, so landing it would also be scope creep beyond the binding plan.  Recorded for
the manager; not landed.

---

## N1 (nit, step 1): FIXED - the `q == 2` early return says BWAIT

**The finding.** The `ram_reclaim` `q == 2` early return (`generate.cpp`, `if (q == 2) { ram_short = true; return 2; }`)
waits without saying BWAIT - a slot held for the pipeline to drain emits no protocol line, so the server's 10 s
heartbeat carries it no reason.  A pre-existing wait path; the plan's emission is on the shortfall path.

**What I changed (`0f8b6d75a0`).**  The `q == 2` arm of `slot_grow_or_end` now emits `BWAIT <slot> memory` through the
protocol writer, gated by `sl.bwait_mem` and cleared on grow / `slot_end` exactly as step 1's shortfall wait (the
`return 2` path below it) is - so both holds of the function say the same line, once per wait, and the heartbeat
carries the reason for both.  The slot still returns 2 (held, retried at the next settle); only the line it says
changes.  The one source pin over the function - `serve/test_paul_kv_giveway`'s `slot_fit(b, need, false, quiet, 0)`
in `slot_grow_or_end` - anchors the two `slot_fit` calls this edit does not touch (both intact), so it still resolves.

**Verified.** `g++ -std=c++20 -fsyntax-only` over the gpu::fake stub (the prior run's setup) parses the whole of
`generate.cpp` with **81 errors - every one a missing-CUDA-symbol stub gap** (`cudaDeviceProp`, `cudaGraphExec_t`,
`cudaPeekAtLastError`, ...) or the `STRATA_VERSION` macro, the same 81 the review counted, and a line-number scan
confirms **none** inside the edited region (18996-19035; the nearest hits, 16778 and 19348, are both stub gaps).  No
new error.  `test_paul_kv_giveway` is not a plan-named module, so it is not run here (left to the manager's on-card
batch).

---

## N2 (nit, test/report attribution): FIXED - the glue test now actually pins the cost tie-break

**The finding.** REPORT section 4 lists "cost breaks ties inside a rank only" among the glue test's pins, but the
glue test's cost-tiebreak checks (the give-order log records ranks only; the `releases()` counts) could not tell
cheap-before-dear apart - both orderings passed.  The property is pinned one level down at the broker
(`broker_test`), so there was no coverage gap - only the glue test's comment and the report's attribution overstated
what its checks pinned.

**What I changed (`d35c01770d`).**  Rather than walk the attribution back, this makes it true: `FakeEvictable` now
counts the bytes it actually gave (`released_bytes`, additive - no existing check changes), and
`test_cost_tiebreak_inside_rank` pins the order by those bytes.  150 are asked and each rank-3 holder has 100, so
cheap-first (cost 1.0 before dear 9.0, MEM-7's tie-break inside the rank) means the cheap one gives all 100 and the
dear one 50 of its 100; dear-first would reverse the two.  The new check pins
`cheap.released_bytes() == 100 && dear.released_bytes() == 50` - the ordering the old checks could not see - and the
test's comment is rewritten to say exactly what it pins.  The glue test's attribution is now true of its checks.

**Verified.** `grow_path_test` rebuilt fresh (rc 0, zero warnings) and run rc 0 - **37 checks passed** (+1 the new
byte pin); the order log's rank sequence and the wait-not-end / claim-growth checks unchanged.

---

## N3 (nit, report mechanics): FIXED - the report's house-mechanics claim corrected

**The finding.** REPORT sections 1 and 11 said "REPORT-*.md is on the repo's info/exclude" and "committed with `-f`",
but `.git/info/exclude` is empty, `.gitignore` carries no REPORT/REVIEW pattern, and `REPORT-p3-grow-path.md` was
added by `8279981fd8` as a normal tracked file (`git check-ignore` rc 1).  A harmless mis-statement about house
mechanics.

**What I changed (`fe2ed44f8b`).**  Corrected in place, both places (the header and section 11's run-brief line): the
report is a **normal tracked file**, not gitignored in this worktree (`git check-ignore` reports it unignored), added
by name in `8279981fd8`, with a short parenthetical noting the N3 correction.  Verified the facts: this is a **linked
worktree** (`.git` is a 62-byte pointer file; there is no worktree-local `info/exclude`), and the effective exclude -
the common gitdir's - lists `FIX-REPORT.md` (so `FIX-REPORT.md` is ignored and rides `-f`) but **no** `REPORT-*.md`.
No content of the report's findings, steps or conclusions is touched - only the two mechanics sentences.  (This
`FIX-REPORT.md` is on that common exclude, so it is committed with `-f` - the house way for an ignored report file.)

---

## Verification summary (CPU only, one at a time)

* **`grow_path_test`** - the plan's step-5 module - rebuilt fresh `g++ -std=c++20 -Wall -Wextra -Werror` (rc 0, zero
  warnings) and run rc 0: **37 checks passed** (31 at the review; +5 M1's book-after-grant test, +1 N2's byte pin).
  The `mem.give{...}` lines still show one per give and the table's rank order intact.
* **`claims_test`** - run as a CPU-only regression on the claim-book header (`claims.hpp`) M1 touched; a direct
  dependency of the change, not a broad suite.  Rebuilt and run rc 0: **3,965,462 property checks OK** - `book_grant`
  is additive and regressed nothing.
* **`generate.cpp` syntax check** - a compile check, not a test module: `-fsyntax-only` over the gpu::fake stub, 81
  errors all pre-existing CUDA-stub gaps, none in the N1-edited region (above).
* **No `engine_lines` host test was run** - the review verified none anchors the changed region, so there was nothing
  to run (REPORT section 6, confirmed).  No test module beyond the above was run.
* **No GPU**: no CUDA/HIP test binary, no engine started, no `nvidia-smi`.  `serve/qfn_engine.py` and `serve/server.py`
  untouched.  No `SAGUARO_*` env read added.  No Monitor/web change (OBS-1).

## GPU work left for the manager (never run here - the cards serve other work)

Carried from REPORT section 8, plus the rewiring F1 leaves open:

* **The engine build** with step 1 + N1 (and, when the rewiring lands, steps 2-4's): the CUDA + HIP gfx906 + Mac Metal
  builds of `generate.cpp` are only compiled with a real toolkit (none here; the gpu::fake stub is incomplete for it by
  design).  Step 1's and N1's changes are CPU-syntax-clean, but only the toolkit build proves they link.
* **The rewiring (F1, steps 2-4)** itself: needs a real toolkit to compile and CB2's card batch to verify; REPORT
  section 7 is the concrete plan, with M1 now landed as its foundation.
* **CB2 card batch** (the plan's exit for this job), once the wiring lands: **GM on every host** (mangonel, mortar,
  Paul, the Mac - the `BWAIT`/heartbeat path end to end); **G1** (a normal load + short conversation, the happy path
  unchanged); **G3** - **resume**, **lone chat after a neighbour**, **decode during a 65K read** - plus Q7's order
  change (`saguaro_return_after_give_total`, a resume TTFT regression beyond noise go to Ken with the numbers).  All
  blocked on the wiring landing.
* **The live Q13 bug's proof**: a conversation that grows into a full card WAITS (`BWAIT memory`) and is answered when
  memory frees - never ended `ram`/`vram`/`length` with tokens already out.
* **`pin_budget_test`** and the engine's own ctest seats that need a GPU toolkit (unchanged from the base).
* **`serve/test_paul_kv_giveway`** (and the other `test_paul_kv_*` source-pin modules) on the manager's tree after the
  rewiring - their pins guard the regions F1's rewiring would touch.

## Run-brief conformance

CPU only - no GPU, no CUDA/HIP test binary, no engine started, no `nvidia-smi`; the GPU work is listed above.  Stayed
inside the worktree (relative paths only; `scratch/fix-p3-grow-path/` for the build and logs, which is gitignored).
Ran the plan's test module (`grow_path_test`) and the claim-book regression (`claims_test`, the header M1 touched),
one at a time; the `generate.cpp` syntax check is a compile check, not a test module.  Did not edit
`serve/qfn_engine.py` (untouched) and did not hand-edit any generated file.  No sub-agents.  No questions asked (the
F1/M2 why-nots are decided and recorded here).  No `cd`/`cd ..`, no `git stash`.  Committed after each fix, named
paths only (never `git add -A`); no Co-Authored-By / Claude-Session / Assisted-by lines.  This `FIX-REPORT.md` is on
the repo's common `info/exclude`, so it is committed with `-f` (named path, never `git add -A`).