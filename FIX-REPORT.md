# FIX-REPORT - response to REVIEW-RESULT.md (d146f994d3), round 3, branch `saguaro/q1-p3-grow-path`

Every finding in REVIEW-RESULT.md round 3, and for each one **what I changed or why not**.  This round lands all
three FIX-FIRST grounds: **F1** (the correctness bug - the conversations' ranks (3)/(6) dead on the main
admission path), **F2** (plan item 2's "per card and host" - the host target) and **F3** (plan item 3's
"slot_fit keeps only the backing call"), plus N-claims and the two cheap nits.  M2 stays the manager's scope
call, unchanged; the claim-log-volume nit stays (the plan requires the line).  No GPU was touched; the GPU
work is listed for the manager at the end.  The prior FIX-REPORT (773224f8b3) is replaced by this file.

Commits this round, in order (each `git add` named the files, never `git add -A`; no attribution lines):

| commit | finding | what it does |
|---|---|---|
| `4ff2c8e524` | **F1** (HIGH, the FIX-FIRST driver) | conv_park's guard no longer reads the admission's own run flags as "someone else in flight" - ranks (3)/(6) are live on the main admission path again |
| `ea4d0452b0` | **F2** (conformance, item 2's "and host") | the host target is wired - the Broker walks the host (Where::host_pinned, available_host_bytes as the free figure), rank (1) saved_ram_copies reachable |
| `7f50498a62` | **F3** (conformance, item 3's "slot_fit keeps only the backing call") | slot_fit thinned to the backing call - its expert-cache floor give and the dead floor parameter are gone; the working-minimum give rides the Broker's rank-7 seat; the source pin updated to the new mechanism |
| `f780e1daa1` | **N-claims** (LOW) | a failed admission releases its claim - charged_cells / free_cells stay true |
| `957d87ed2a` | **nit** (spurious BWAIT) | the admission's BWAIT is said only after the fit fallback (and the RAM reclamation) has failed |
| (this file) | M2, claim-log nit, stale-pin nit | the why-not / where-it-died records below |

---

## F1 (HIGH - the FIX-FIRST driver): FIXED - the conversations' ranks (3)/(6) fire during the admission again (`4ff2c8e524`)

**The finding.** `conv_park` opened with `vram_reclaim`'s guard (`conc_serving || in_prompt_read ||
adm_active || share_live || cy_held_n > 0`, generate.cpp:21396), but `conv_park` runs only *inside* the
admission - `adm_run` sets `adm_active`/`in_prompt_read` (and `conc_serving`, when not `stage_serving`)
before `adm_prepare` -> `slot_admit_fit` -> the Broker's walk -> the ranks (3)/(6) release hook ->
`conv_park`.  The guard returned 0 on its first line every time, on the path that needs it: the drop loop
was removed but not replaced, so a VRAM-short admission with an exhausted expert cache and idle
conversations holding the bytes (Paul's 164K/180K, REPORT 5.4) ran table-exhausted -> `needs_pause` ->
BWAIT -> the fit fallback -> `ram_reclaim` (RAM-only) -> BRA where it used to park and succeed, and
Q7/D-002's order (conversations before experts) was not realised during admission.

**What I changed.**  The guard now keeps only what is genuinely "other work in flight":

* `grow_quiet()`/`pipe_inflight()` (the check above it, unchanged) - a window or read in flight on the
  card parks nothing.  Per the review's own suggested shape, this is the meaningful quiet check: the
  admission has drained the cards (`pipe_drain` before the fit), so the cards are quiet when the walk runs.
* `share_live` - a share live on another thread still takes nothing.
* `cy_held_n > 0` - reads held at a piece boundary (their loans stay) still take nothing.  Kept
  deliberately: it is not the admission's own flag in the F1 mechanism, and SAGUARO_READ_YIELD's held-read
  state is exactly where vram_reclaim's "nothing is taken then" policy belongs; the F1 scenario (the main
  admission path, no held reads) is unaffected.
* The admission's own `adm_active` / `in_prompt_read` / `conc_serving` no longer block.  The per-candidate
  busy set (`conv_cands`: active/reading/partial/queued/paused/admit/skip slots) still excludes every slot
  with work of its own - the same per-slot busy checks the drop loop it replaces had, and nothing more.

  The comments at the hook (generate.cpp:18928) and the guard (generate.cpp:21445) now say why the copied
  guard was wrong, so the next reader does not re-copy it.

**The releasable/release inconsistency the review noted** (releasable reports the bucket's held bytes
without the guard while release returned 0 under it): with the guard fixed, release answers 0 only when the
cards are genuinely not quiet (or a share is live / reads are held) - the honest "not now" - while
releasable keeps reporting what the bucket holds (the Broker handles a holder that gives nothing and moves
on, gracefully).  The guard lives in the release action (`conv_park`), which is where the decision belongs;
releasable stays a pure figure.  No change there.

**Why CPU verification did not catch it before, and what verifies it now.**  `grow_path_test` drives the
glue on fake evictables; `conv_park` and its guard are engine-side with no CPU build of the admission
path.  This round verified the file still compiles (the error set byte-identical to the pre-edit baseline,
below); the on-card proof is CB2's G3 arms (resume, lone chat after a neighbour, decode during a 65K
read) - listed for the manager.  The fix is the guard's shape: with the admission's own flags no longer
blocking, the walk's rank (3)/(6) release reaches `conv_park` on the main path exactly as the comments
always claimed.

## F2 (MEDIUM - conformance, plan item 2): FIXED - the host target is wired (`ea4d0452b0`)

**The finding.**  Only device targets were built; the Broker's free-bytes source answered 0 for anything
but `Where::device`; so the host side of the walk never ran on the engine path and rank 1
(`saved_ram_copies`, a host-RAM holder) was registered but unreachable - the plan's "per card **and
host**" was missing (the old FIX-REPORT's deviation 4: "the host's free figure has no engine API yet").

**What I changed.**  Three parts, all in generate.cpp:

* **The free figure.**  The Broker's free-bytes source answers `Where::host_pinned` with
  `strata::core::available_host_bytes()` - the engine's host free figure already in use (MemAvailable
  under the cgroup limits and the operator's cap, conversation_memory.hpp; the same call the
  conversation-cache paths at generate.cpp:13567/20994 make).  The "no engine API" premise was wrong -
  the API exists and generate.cpp already calls it.  An **unknown** RAM reading answers `UINT64_MAX`: the
  host walk is then a no-op (granted, nothing given - today's path) rather than reading "zero free" and
  dropping RAM copies on a box whose RAM cannot be measured (fail-safe, stated in the comment).
* **The target.**  `slot_admit_fit` builds one host `GrowTarget` (`Where::host_pinned`, `kNoDevice`) for
  the claim's bytes the slot's host copies do not already pin: a stage whose host copy is pinned whole
  (`session_host_backed_cells < 0` - its RAM is committed) asks nothing; an elastic one asks the claim's
  bytes less what it pins now (`session_host_backed`).  Mirrors the device targets' "claim minus what is
  already backed" shape.
* **The walk.**  On the host target the Broker reaches rank (1) `saved_ram_copies` (coldest-clean order,
  the unsaved written first - LIFE-11) and ranks 2/4 (page cache, PLE rows) when the load region has set
  their figures; the device-only holders answer 0 for the host (`ExpertVramEvictable` filters to
  device/unified, evict_experts.cpp:298-300).  A healthy box is granted with nothing given (free >= ask),
  so the happy path is unchanged; the kept `ram_reclaim` loop still covers the RAM-short admission as
  today (deviation 2 stands - the plan names only the drop loop and the expert-first give).

**Verified:** the syntax check (below); rank 1's reachability is structural (the hook answers every
  non-device `Where`, generate.cpp:19005/19015 - unchanged; the target is the missing piece).  The
on-card proof (a RAM-short admission giving through rank 1) is CB2's.

## F3 (MEDIUM - conformance, plan item 3): FIXED - slot_fit keeps only the backing call (`7f50498a62`)

**The finding.**  The plan's item 3 clause "`slot_fit` keeps only the backing call the broker's releases
feed" was not met: `slot_fit` kept its own give logic (the expert-cache floor give) and was still called
with floor 0 as the admission's and the grow's fallback (the old FIX-REPORT's deviation 1: "the one place
the wiring is deliberately not a pure replacement").

**What I changed.**  In generate.cpp:

* `slot_fit` loses its give block (`if (!give_on || gv[k].lo <= floor) return 1; ... give(k, ..., floor)`)
  and the now-dead `floor` parameter.  A budget short after the fit/rest paths is simply no memory
  (return 1); the return-2 path (a card that could give but is busy) survives via the rest-candidate
  check.
* All eight call sites drop the floor argument: the admission's fits (x2), `slot_grow_or_end`'s (x2), the
  neighbour-slots step-ahead (was `give_floor`), `adm_prepare`'s two pre-fits, the fast-lane eligibility
  fit.
* Comments updated (the fit's doc, the admission's kWaitMemory block, the ram_reclaim-loop note,
  `slot_grow_or_end`'s two notes).

**The guarantee stands, moved through the table** (RULE-context-wins-over-caches, Q7/D-002): the
admission's walk (`grow_glue.admit`) and the step boundary's grow (`grow_glue.grow`) run the Broker's
rank-7 seat - sized for the working minimum 0 (`make_vram_evictable(k, 0)`) - BEFORE the fit, so an
admission or a decoding slot's grow still finds the expert cache at its working minimum, given through
the table's order.  The routine give (`give_floor`) is `giveway_step` / `free_to_driver`'s own, untouched.

**Behaviour notes for CB2** (the review measured the removed fallback give as a no-op when the table
served the ask; these are the places it could have fired and no longer does):

* the admission's and grow's fallback fits no longer re-give what the table already gave (the no-op case);
* the neighbour-slots step-ahead loop (was floor `give_floor`) and `adm_prepare`'s pre-fits lose their
  give - a slot they leave short grows later through `slot_grow_or_end`, which runs the Broker;
* the fast-lane eligibility fit: a read that does not fit now takes the queued way (which may make room
  through the Broker) instead of giving the cache inside the eligibility probe - the comment's own
  fallback, one step later.

**The source pin** (`serve/test_paul_kv_giveway.py`): the anchors pinned the old signature
(`slot_fit(..., 0)`, `int64_t floor) -> int {`).  Updated to the new mechanism - the admission's Broker
walk, the rank-7 seat at working minimum 0, the thinned call sites (x2/x2), `give_body`'s floor and the
routine floor - and **strengthened**: the test now asserts the fit's floor give is GONE
(`assertNotIn("if (!give_on || gv[k].lo <= floor) return 1;")`) alongside the existing
`assertNotIn` for the old routine-floor form.  No test changed from answered to refused; no assertion
weakened.  The module is the manager's to re-run (source-pin, GPU-free but engine-source-guarding); its
anchors were verified to resolve by grep this round (counts 1/1/2/2/4/1/1 for the `assertIn`s, 0 for the
`assertNotIn`s).

## N-claims (LOW): FIXED - a failed admission releases its claim (`f780e1daa1`)

**The finding.**  `slot_admit_fit` books the claim before the Broker's walk; if the admission then failed,
nothing released it (release fires only at `slot_end` and the three park paths) - `charged_cells`
over-counted and `free_cells` under-counted until the slot's next admission, skewing the `kNeedsRoom`
prediction and the claim line.

**What I changed.**  The two post-booking failure returns - the device-sync failure in the start-over
loop and the no-room refusal - now call `grow_claims.release(ckey)` before returning false (idempotent; a
retry re-admits and re-claims, charging the difference as today).  The pre-booking device-sync return at
the top of the function needs nothing (no claim yet).

## Nits

* **Spurious BWAIT on a served-by-fallback admission: FIXED** (`957d87ed2a`).  The BWAIT block moved
  below the fit fallback and the `ram_reclaim` loop and is gated by `!ok`: a served admission says
  nothing; a held one says its reason once, gated by `bwait_mem`, cleared exactly as before (served fit,
  `slot_end`, the grow path).  No source pin covers the admission's BWAIT ordering (the QE-side line
  tests fake the engine's lines; untouched).
* **Stale pin comment ("x3", test_paul_kv_giveway.py:266): FIXED - it died with the old anchor.**  The F3
  pin rewrite carries the comment at the truth (x2) over the new call shape.
* **Claim-log volume: NOT fixed - required, left as is.**  The claim-per-admission line is plan step 4's
  own required line ("the claim per admission"); gating it would drop a required log.  It is one stderr
  line per admission, the house logger's shape, no Monitor change (OBS-1).  Left.

## M2 (LOW, carried from round 2): NOT fixed - the manager's scope decision, carried unchanged

**The finding.**  Two paths still end a RUNNING answer `vram` for memory - the YaRN-move failure
(`slot_end(b, "vram", true)` under `SAGUARO_YARN_ELASTIC`) and `end_slots_vram` when a window finds no
VRAM on its stage.  Outside plan step 1 / Q13's `slot_grow_or_end` scope, so **not a conformance miss** -
but the plan's title "memory never ends an answer" is not yet true engine-wide.

**What I changed: nothing - and why not.**  The review frames M2 as outside the plan's scope and the
prior round recorded it as the manager's scope call; landing it here would be scope creep beyond the
binding plan, and the two paths have semantics distinct from `slot_grow_or_end` (a YaRN-move failure and
a multi-slot end) that a blind change could get wrong.  Recorded for the manager; not landed.  (The line
numbers have moved with this round's edits; the paths are unchanged.)

## Deviations ledger (the prior round's, updated)

1. ~~`slot_fit`'s give-to-0 stays as a safety net~~ - **resolved by F3**: the give is gone; the
   Broker's rank-7 seat carries the working-minimum give through the table.
2. The `ram_reclaim` loop stays - **stands** (the plan names only the drop loop and the expert-first
   give; RAM-short admissions are covered by it as today, now with the host walk feeding it).
3. `pool_cells` is derived, not configured - **stands**; CB2 confirms.
4. ~~The host target is open~~ - **resolved by F2** (above).
5. Rank 5 (`expert_ram_tier`) unwired - **stands** (no live `ExpertRamEvictable` is built in this tree;
   the class exists, evict_experts.hpp; the walk skips the rank).  Recorded for CB2, not invented here.
6. The per-bucket recency split of the park order and the exact byte accounting - **stands** as CB2's G3
   resume arm's check; the pick itself is the tested coldest-first.

## Plan conformance after this round

| plan item | state |
|---|---|
| 1 - the wait never ends a decoding slot (Q13/CTX-1, CTX-2) | done (prior rounds; unchanged) |
| 2 - admission through ClaimBook + Broker, **per card and host**, the drop loop and the expert-first give replaced by the table's order | **done**: wired `4b736da5f0`, F1 `4ff2c8e524` (ranks (3)/(6) live on the admission path - the drop loop's replacement replaces it), F2 `ea4d0452b0` (the host target), F3 `7f50498a62` (the expert-first give is the table's rank-7 seat, not the fit's); Q7's order change is said here and in the prior report's F1 section, and with F1 it is now realised during admission (conversations before experts) |
| 3 - growth through ClaimBook at the step boundary; **slot_fit keeps only the backing call** | **done**: growth `4b736da5f0` + M1 `de94731668`; the clause landed by F3 `7f50498a62` |
| 4 - the log: one `mem.give` per give, the claim per admission, no Monitor change | done (`4b736da5f0`; unchanged) |
| 5 - the CPU test of the glue; update pins of `ram`/`vram` ends; run ONLY those + the engine_lines host tests | done (`48007cdf32` + M1 + N2); this round re-ran `grow_path_test` (below); the giveway source pin was updated to F3's mechanism (a strengthening, above) and is the manager's to re-run; no `engine_lines` host test covers the changed region (verified in the prior round, none added since) |
| 6 - REPORT with Rules checked + the CB2 steps | done (prior rounds; the CB2 list below is updated for this round) |

## Verified (CPU only)

* `generate.cpp` `-fsyntax-only` against the **in-tree GPU stubs** (`src/gpu/fake`): the error set is
  **byte-identical to the pre-edit baseline** after every one of the five code commits - 81 errors, all
  pre-existing stub gaps (cudaGraphExec_t, cudaDeviceGetPCIBusId, STRATA_VERSION, ...) outside the diff;
  the two nearest errors are the same stub gaps shifted by the inserted lines
  (`scratch/fix3-p3-grow-path/baseline_errors.txt` vs `f1/f2/f3/nclaims/bwait_errors.txt`).  `-Wall
  -Wextra` shows no unused-parameter/variable warning from the thinned `slot_fit` signature.  (The prior
  round's check against the real CUDA 13.1 headers at `/usr/local/cuda` was rc 0; this round stayed
  inside the worktree, so the stub baseline-diff is the check - the toolkit builds remain owed to the
  manager below.)
* `grow_path_test` (the plan's step-5 module) rebuilt fresh `g++ -std=c++20 -Wall -Wextra -Werror`
  (rc 0, zero warnings) and run rc 0: **37 checks passed** - equal to the prior round's count (the glue
  is untouched by this round's fixes); re-run after the last commit, same result.
* The `test_paul_kv_giveway.py` anchors over the rewired region verified to resolve by grep (counts
  above); `test_paul_kv_180k_2.py` / `test_paul_kv_rc3.py` pin `session_slot_fit(u, 1, true)` (the park
  paths) - untouched; `test_batch_admit_fallback.py`'s anchors (the admission classification, BADM) -
  untouched.
* No test changed from answered to refused; no assertion weakened (the giveway pin update adds an
  `assertNotIn` - a strengthening).  `serve/qfn_engine.py`, `serve/server.py` and
  `tools/saguaro/extract_qfn_engine.py` untouched (0-line).  No new locks; every new line is on stderr or
  the protocol pipe's lock-free write.  No secrets, no outside-repo paths in the diff.

## GPU work owed to the manager (never run here - the cards serve other work)

* The engine's **CUDA + HIP gfx906 + Mac Metal builds** with steps 2-4 and this round's F1/F2/F3:
  `-fsyntax-only` proves the file parses; only the toolkit builds prove it **links** - and the Metal
  target's `evict_experts.cpp` / `evict_ple_cache.cpp` seats (engines/qfn/metal/CMakeLists.txt:152-153)
  are exactly the kind of thing a link proves.  (The prior round's rc-0 check was against the real CUDA
  13.1 headers; this round's was the in-tree stub baseline.)
* **CB2 card batch**: GM on every host (mangonel, mortar, Paul, the Mac - the BWAIT/heartbeat path end to
  end); G1 (a normal load + short conversation, the happy path unchanged); **G3** - resume, lone chat
  after a neighbour, decode during a 65K read - plus **Q7's order change** (`saguaro_return_after_give_total`,
  a resume TTFT regression beyond noise to Ken with the numbers).  G3 is the arm that proves F1 (the
  conversations' ranks live during admission now), measures F2's host walk (a RAM-short admission giving
  through rank 1) and F3's moved give (the fallback no longer re-gives; the neighbour step-ahead and the
  pre-fits lean on the Broker).
* The live Q13 bug's proof: a conversation that grows into a full card WAITS (`BWAIT memory`) and is
  answered when memory frees - never ended `ram`/`vram`/`length` with tokens already out.  (With the
  BWAIT nit fixed, the wait line now appears only for a genuinely held admission.)
* `pin_budget_test` and the engine's own ctest seats that need a GPU toolkit (unchanged from the base).
* The `test_paul_kv_giveway` source-pin module on the manager's tree - its anchors were updated to F3's
  mechanism and verified to resolve by grep, but the module guards the regions this round rewired, so
  the re-run is the manager's (as are the other `test_paul_kv_*` / `test_batch_admit_fallback` pins).

## Run-brief conformance

CPU only - no GPU, no CUDA/HIP test binary, no engine started, no `nvidia-smi`; the GPU work is listed
above.  Stayed inside the worktree (relative paths only; `scratch/fix3-p3-grow-path/` for the builds and
logs, gitignored).  Ran only the plan's named test module (`grow_path_test`), one at a time; the
`generate.cpp` syntax checks are compile checks, not test modules.  Did not edit `serve/qfn_engine.py`
(untouched) or any generated file.  No sub-agents.  No questions asked.  No `cd`/`cd ..`, no `git stash`.
Committed after each finding, named paths only (never `git add -A`); no Co-Authored-By / Claude-Session /
Assisted-by lines.