VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT - p3-evict-experts (1.4 P3 item 3): the expert VRAM cache (rank 7) and the expert RAM tier (rank 5) as Evictables

Read-only review of `git diff bcd95ddcbc54fccfb97f88c226f8a827bbb9d2b7..HEAD` (four commits: `c92fe6f5c3`
the two Evictables, `e5b9a25dd9` the CPU tests, `964ef55fa4` the wiring, `01133a20f2` the report) against
PLAN-p3-evict-experts.md and REPORT-p3-evict-experts.md. No blocking finding: every plan item is done with a
commit, the moved give/take-back mechanism reproduces `give_body` / `take_back` faithfully (same logic, the
same log lines byte for byte, the give band's `lo`/`top` moved in place so the gauges, `elastic_idle` and the
crossing guard still read them live), the feature-OFF path is unchanged (the new code runs only from
`give_body` / `take_back`, which run only when the give path is on), no new locks and no nested acquire,
`serve/qfn_engine.py` untouched, no test weakened (the diff only adds the new test module), no paths outside
the repo, no secrets. Nits below, all disclosed by the report or cosmetic. The final tree re-verified
CPU-only in this review: `evict_experts_test` **34 checks PASS** (rc 0, not a 77-skip), the two ported
expert-cache fake tests both PASS, and `evict_experts.cpp` is `-Wall -Wextra` clean (rc 0).

## Findings

### Blocking (FIX-FIRST triggers) - none

- No required plan item is skipped: see Plan conformance below, every numbered item done with its commit.
- No test changed from "answered" to "refused/fails" and no assertion weakened: the diff ADDS
  `engines/qfn/tests/core/evict_experts_test.cpp` and does not touch the two ported expert-cache fake tests
  (`expert_cache_per_layer_test.cpp`, `expert_cache_segmented_test.cpp` are not in the diff - re-run
  unchanged, both PASS). The CMake changes only add the `evict_experts_test` target (CMakeLists.txt:2309-2320)
  and add `evict_experts.cpp` + the `../../include` crossing to the `strata` target
  (engines/qfn/CMakeLists.txt:1272,1281-1285); no test is removed or loosened.
- Correctness of the moved mechanism, checked line by line against the base's `give_body` / `take_back`
  (`git show bcd95dd:engines/qfn/src/program/generate.cpp`): `ExpertVramEvictable::give_chunks`
  (evict_experts.cpp:102-216) reproduces `give_body` - the coldest-first loop, the move-a-hotter-expert-into-
  a-colder-slot, the `lend_lo` loan floor, the four `SAGUARO_DEBUG_SLOT_GUARD` crossing checks ("gives a slot
  up to the budget", "moves a hotter expert into a slot", "unmaps the given slots' chunks for the budget",
  and in take-back "maps budget chunks back into the cache"), the sync-then-upload-then-unmap order, and the
  give log line. `take_back_chunks` (evict_experts.cpp:218-296) reproduces `take_back` - the hole count, the
  one-run-from-the-lowest-hole `map_range`, the `lo` advance, the profile-hottest refill with the copy-up then
  device-sync then residency-mirror then upload order, and the take-back log line. All five log strings are
  byte-identical to the base's `fprintf` (compared against the removed lines in the diff); the default log
  hook IS the engine's stderr line (`emit`, evict_experts.cpp:38-44), and the engine builder leaves
  `plumbing_.log` null (generate.cpp:17395-17419), so the engine's output is unchanged. The test's first
  block exercises the give line and block 3 the refill line; the run printed the engine's line verbatim.
- The give band is shared in place, not copied: the builder passes `&v.lo`, `&v.top` (generate.cpp:17422) and
  the class moves `*lo_`/`*top_` (evict_experts.cpp:147,256), so every live reader of `gv[k].lo`/`gv[k].top`
  - the KMEM / give_tail gauges (generate.cpp:18147,18195,18349-18352), `elastic_idle` / relief
  (generate.cpp:18028,18072), the crossing guard's region data (generate.cpp:17215-17219), `slot_fit`
  (generate.cpp:17721,17738,17814) - sees the give's updates exactly as before.
- Feature-OFF unchanged: `gvev` / `evictable(k)` are reached only from `give_body` / `take_back`, which run
  only on the give path (`give_on`); the only unconditional new code is the `gvev(gv_parts)` vector of null
  pointers (generate.cpp:17390) and the `evictable` lambda's definition (not called unless a give runs). With
  the give path off, neither class method runs, so the OFF path is byte-identical.
- Locks / threads / stdout: no new lock is acquired and no non-reentrant lock is nested (the class methods
  take no lock; they call the same `qsa_slot_budget_give/take`, `device_sync`, `give_upload` the lambdas
  called). `give_parallel`'s one-thread-per-card (generate.cpp:17540-17542) each constructs its own
  `gvev[k]` - every `k` appears at most once in `needs` (generate.cpp:17520-17532), so the lazy construction
  (generate.cpp:17392,17420) is race-free; `gv` is `push_back`'d once at setup (generate.cpp:17161) and never
  resized again, so the evictable's `&v.lo`/`&v.top` and the hooks' references to `main()`'s locals stay valid
  for the object's lifetime (the threads are joined before `main()` proceeds). The give log goes to stderr
  (`emit` -> `std::fputs(..., stderr)`), as the base's `fprintf(stderr, ...)` did - no stdout/stderr
  interleaving change.
- Generated file: `serve/qfn_engine.py` is untouched (0-line diff in the range); it is the source in this
  tree (the brief's `engines/qfn/serve/server.py` + `tools/saguaro/extract_qfn_engine.py` generator route is
  absent here), so there was nothing to regenerate.
- No paths outside the repo and no secrets: the new `../../include` / `../../src` crossings
  (engines/qfn/CMakeLists.txt:1280,1285) resolve to `<repo>/include` and `<repo>/src` (engines/qfn is two
  levels down), the same crossing the settings reader and HIP compat layer already use; a scan of the diff
  for `/tmp`, `/opt/llm`, `/data/llm`, `/home`, password/secret/token/key found nothing.
- Tests re-run CPU-only in this review (the plan's modules, one at a time, on `gpu::fake`, no GPU / no engine
  / no nvidia-smi): `evict_experts_test` PASS (34 checks, rc 0); `gpu_fake_expert_cache_per_layer_test` PASS;
  `gpu_fake_expert_cache_segmented_test` PASS; `evict_experts.cpp` `-fsyntax-only -Wall -Wextra` rc 0, no
  warning. The build tree was already current (`ninja: no work to do`).

### Nits (non-blocking)

- **N1** - The `Give` telemetry counters (`gives` / `backs` / `evicted` / `moved` / `refilled`,
  generate.cpp:17098) are no longer incremented by the class. They are write-only in this tree - the only
  reads of those names are `kvg.evicted` / `kvg.refilled` at generate.cpp:31270, the separate elastic-K/V
  give-way (`kvg`), verified by grep over the whole file - so there is no observable change today. Disclosed
  (report open question 4). Noted so a future gauge or the Broker that reads `gv[k].gives` knows the class
  would need a hook to increment them; the class tracks `gives_`/`backs_` internally.
- **N2** - `ExpertRamEvictable` (rank 5) is built and tested but not wired to a call site: the RAM tier's
  give-way lives in the serve loop's `park_tick`, and rewiring it is P3-BREAKDOWN's p3-foreign-pressure row
  (the RAM-pressure-order / oom_priority work), which the plan leaves out ("move the mechanism, not the call
  sites"). Plan item 1 requires the class to exist (it does, and block 4 pins its arithmetic); the wiring is a
  later task's, not this plan's. Disclosed (report open question 3). The class is inert until then.
- **N3** - The class adds defensive guards the base did not have: a `bb == 0` skip in the move and the
  take-back refill (evict_experts.cpp:165,270) and bounds checks (`i < residency_->size()` at :132,142,270;
  the `owner[*lo_]` range check at :154). None fire in the engine - a valid layer's `blob_bytes` is > 0
  (expert_layout.hpp:35: `native ? bytes[layer] : BLOB`) and the indices are in range - so behaviour is
  unchanged; the `bb == 0` skip is arguably more correct than the base's 0-byte "move" (which would mark a
  slot holding an expert without copying it). Cosmetic.
- **N4** - The deep / working-minimum give (floor 0, paul-kv-giveway-164k) still passes floor 0 through
  `give_chunks` (generate.cpp:17814), so it can take `lo` below the staging ring; this preserves the base's
  behaviour and the context-wins rule (RULE-context-wins-over-caches - a refusal or truncation because a
  cache would not yield is the bug). The "ring never cut" property the test's first block pins holds for the
  routine give and the Broker's `release()` (which floors at `staging_`, evict_experts.cpp:308), not for the
  deep give. Disclosed (report §6.1). The engine builder passes the routine floor (`give_floor`) as
  `staging_slots` until p3-grow-path's Broker sizes the real ring (report open question 1) - which also keeps
  plan item 2's "same behaviour" true (the routine give still stops at 128 today).

## GPU work owed to the manager (none run in this review - no GPU, no engine, no nvidia-smi)

Carried from REPORT-p3-evict-experts.md §5 and verified against the tree:

1. **The engine LINK.** This tree has no ggml / llama.cpp checkout (`third_party/llama.cpp` absent), so the
   `strata` target cannot configure or link here. `generate.cpp` and `evict_experts.cpp` are compile-checked
   (`-fsyntax-only` over the real CUDA headers, 0 errors, no new warning) and `evict_experts.cpp` is built and
   run on `gpu::fake`, but the full engine build + link is the manager's, with the real ggml checkout.
2. **CB1 G1 (greedy-identical) and the G3 speed rows.** GPU correctness / speed checks on a real card. The
   give's behaviour and log lines are unchanged (the classes reproduce `give_body` / `take_back`, and the
   routine give still stops at `give_floor`), so G1 should be identical and G3 show no change; the manager
   confirms on a card.
3. **The engine's own ctest** (e.g. `settings_file_test` under the engine's build) runs with the engine build
   - the manager's.
4. **The `evictable(k)` builder's hook wiring** (generate.cpp:17391-17424) is compile-checked only, not
   exercised on CPU - the test constructs `ExpertVramEvictable` directly with its own plumbing. A card run
   with a real give (and `SAGUARO_DEBUG_SLOT_GUARD=1`) would exercise the wiring; the manager's G1/G3 cover it.

## Plan conformance

PLAN-p3-evict-experts.md carries its requirements in three numbered items plus a report requirement; no
PLAN-UPDATE or RCA names further binding items (none exists in the tree). The plan's two constraints - "Don't
change the give ORDER here (that is the broker's)" and "Speed: no change intended" - are honoured (the rank is
read from `config::kGiveWayOrder`, the order is untouched; the give's behaviour and lines are unchanged). Each
requirement, with the commit that satisfies it:

| # | Plan requirement | Status |
|---|------------------|--------|
| 1 | New `engines/qfn/src/program/evict_experts.{hpp,cpp}`: `ExpertVramEvictable` (rank `expert_vram_cache`, 7) over `strata::core::ExpertCache` - releasable = the kept experts above the staging ring (MEM-8: the caller-sized ring, never a compiled 128), release at the caller's quiet point, coldest first; `offer()` maps chunks back hottest first; `ExpertRamEvictable` (rank `expert_ram_tier`, 5) over the RAM tier's giveback policy, coldest first | done (`c92fe6f5c3`, refined `964ef55fa4` - both classes present, both `saguaro::mem::Evictable` with `Owner::experts`, the rank READ from `config::kGiveWayOrder` by `give_rank_of` never retyped (D-002); verified against the table and the policy) |
| 2 | The old give lambdas become thin calls into these classes (same behaviour, same log lines) so p3-grow-path can hand them to the Broker; ledger tag `Owner::experts` | done (`964ef55fa4` - `give_body` / `take_back` are thin calls into `give_chunks` / `take_back_chunks`; `give` / `give_parallel` / `elastic_idle` untouched per "move the mechanism, not the call sites"; the five log lines byte-identical; `Owner::experts`) |
| 3 | CPU tests on `gpu::fake`: releasable never cuts the staging ring, coldest-first order, release/offer round trip keeps the bytes; run ONLY the new tests + the ported expert-cache fake tests | done (`e5b9a25dd9`, refined `964ef55fa4` - `evict_experts_test`, 34 checks, the three named properties plus a RAM-tier block; this review re-ran all three named modules one at a time, all PASS) |
| 4 | `REPORT-p3-evict-experts.md` with "Rules checked" (MEM-7 ranks 5/7, MEM-8, MEM-5) | done (`01133a20f2` - §4 covers MEM-7 ranks 5/7, MEM-8, MEM-5, plus D-002, D-008, Q7 and ARCH 5.3/2.3) |

Rules checked: MEM-5, MEM-7, MEM-8 (ref/SPEC-saguaro.md - the SPEC the plan and report name; the brief's
plans/arch-next/SPEC-saguaro.md path is absent from this worktree, no plans/ directory, so the rule ids were
read from ref/SPEC-saguaro.md). MEM-7: the ranks (5 `expert_ram_tier`, 7 `expert_vram_cache`) are read from the
compiled table, coldest first, cost breaks ties inside a rank only, one log line per give, and the give ORDER
is not changed here; MEM-8: the expert VRAM floor is the caller-sized staging ring, releasable and the give
band stop at it, never a compiled 128; MEM-5: the give band and `releasable` stop at the active loan's first
slot, a move never lands in an active loan, and the `SAGUARO_DEBUG_SLOT_GUARD` guard aborts a crossing. Plus
the review's own constraints: read-only (no code edited), no GPU / engine / nvidia-smi, worktree containment,
relative paths only, scratch/ for every temp and log, the plan's test modules one at a time, no sub-agents, no
questions asked, no cd .., no git stash, no pkill/pgrep -f, named-path commit of REVIEW-RESULT.md only.