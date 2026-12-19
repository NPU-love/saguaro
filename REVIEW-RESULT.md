# REVIEW-RESULT.md - mu-1-metal-ledger (local agent review, read-only)

VERDICT: MERGE-WITH-NITS

Re-review of `git diff ba4dc3f9bb7b83bda264738a753e92c64870262a..HEAD` (base ba4dc3f9b = 1.4.0-beta.9, ancestor
verified with git merge-base) against PLAN-mu-1-metal-ledger.md and REPORT-mu-1-metal-ledger.md. The window now
carries the coder's three work commits (4fac0c566 / ee4cf7a10 / d2cba6293), the report (76520811d), the prior
review (71eae5e02, FIX-FIRST over F1 + N1-N5), and the fix pass (94b3ba335 F1, 667fd491d N1, a2c2a858d N3,
86e11a3b2 N2, cd0046741 N4, 7517c4233 FIX-REPORT.md) - 15 files, +963/-101. Every load-bearing claim re-verified
first-hand at the fixed HEAD; the plan-named checks re-run one at a time, CPU only (no GPU binary, no engine, no
nvidia-smi); temp output under scratch/; relative paths only; worktree-contained. The prior review's blocker F1
is fixed and verified; N1-N4 fixed; N5 unchanged by design and disclosed. No new correctness finding. One
info-level nit (the FIX-REPORT's commit count) and the standing disclosures; the Mac/GPU work stays owed to the
manager. No code edited by this review.

## The prior findings, verified at the fixed HEAD

- F1 (was BLOCKER) - FIXED (94b3ba335): engines/qfn/metal/src/mtl_rt.mm:214 reads
  `const size_t pg = 16384, sz = (b.bytes + pg - 1) / pg * pg;` again - the base's shape, verified against
  `git show ba4dc3f9b:engines/qfn/metal/src/mtl_rt.mm`. It pairs correctly with alloc_lazy's logical-bytes
  record: alloc_lazy (mtl_rt.mm:202-208) records the logical bytes via note_replace while munmap needs the page
  rounding of `b.bytes`; free_lazy's `free(b)` un-records the logical bytes (mtl_rt.mm:288-289) and the munmap
  uses `sz`. free_lazy is the live K/V-resize path (window.cpp:3424, kv_resize's `re` lambda at :3421-3426).
  Conformance row 4 ("same sizes, same order, same buffers") is restored; the compile itself can only be proven
  on macOS (owed 1 below) - the fix is the one-word restoration of the base line, verified character-for-character.
- N1 (nit, comment) - FIXED (667fd491d): window.cpp:3579-3580 now reads "the same buffers the Ledger's kv and
  drafter rows count" - the body (window.cpp:3590-3599) still sums the slots' own buffers directly, which the
  comment no longer misdescribes. Comment-only; figures unchanged.
- N2 (disclosure gap) - FIXED (86e11a3b2): REPORT open question 1 (REPORT:93-107) now names every drift term -
  the weights row's host routed device copies (the largest: weights.cpp:185-187 Scope Owner::weights, recorded
  Where::unified via mem_route.hpp:69-74 kRouteUnified, NOT un-recorded by purge_device_allocations at
  engines/qfn/metal/src/gpu/runtime.cpp:327-341 - re-verified: it sets the purgeable state and commits, with no
  Ledger call), plekw_ (window.cpp:893), the dense buffer (stream.cpp:198); the prompt row's MTP prefill
  embedding rows (window.cpp:2712); the pool row's smap term (stream.cpp:482) and the arena_live_ vs Ledger-chunk
  shape (stream.h:55,138) - and says the Monitor's own line is affected the same way, not just the reconcile.
  Every citation re-verified at the source (tests/mu7_host_residency_test.cpp:60,91 sets the residency flag true,
  the test-only world).
- N3 (info) - FIXED (a2c2a858d): REPORT:67 names all four phase-2 skips (mtp.cpp, native_expert.cpp - ggml.h, no
  checkout; pool.cpp - the box's Mac-approximation world; generate.cpp - the sf_json.h include) and labels the
  phase-1 skip (mtp.cpp). My re-run at the fixed HEAD is identical: rc 0, 32 of 33 checked, the same four skips
  (scratch/r2_check_non_linux.log).
- N4 (info) - FIXED (cd0046741): docs/dev/P4-SPLIT-MAP.md:152's R07 row reads the process Ledger's owner rows,
  the range 542-562 (comment block + function), `metal_vram_parts` (549) and `pipe_dbg_env` (636) - both line
  numbers verified against the current tree. The manifest's anchor (tools/gen_region_map.py:53, ("R07",
  "metal_vram_parts", "func")) still resolves (generate.cpp:549); R01's `strata::metal_engine` literal resolves
  (generate.cpp:7,12). --check not re-run (the plan names no region-map check; the anchors grep-verified, as the
  prior review did).
- N5 (info) - unchanged by design, and rightly so: the fake context (mtl_ledger_test.cpp:30-82) pins the hook's
  contract, not mtl_rt.mm's internals (its free_lazy is a bare free, :75 - F1 was the proof). The FIX-REPORT
  states it plainly; the manager reads the 36 green checks as hook coverage, not engine coverage (owed 1).

## Findings, by severity

- None blocking, none above info.
- I1 (info, doc): FIX-REPORT.md:95 says "Seven commits in this pass" but the pass is six (94b3ba335, 667fd491d,
  a2c2a858d, 86e11a3b2, cd0046741, 7517c4233 - five fixes plus the report; verified against
  `git log 71eae5e02..HEAD`). Prose miscount in the fix report only; no code or claim affected.

## The checks the brief names, with evidence

- Correctness bugs: none found at the fixed HEAD. The route: every MTLBuffer creation in the tree rides a
  recorded path (newBufferWith* only at mtl_rt.mm:180 alloc, :222 wrap, :240 wrap_view - unrecorded by design,
  :267 chunked wrap; grep: no newBufferWith outside mtl_rt.mm). frees un-record BEFORE the release (mtl_rt.mm:
  288-289, the mem_route F2 shape); rewrap captures the owner first and moves the bytes under it
  (mtl_rt.mm:302-308); alloc_lazy counts the logical bytes not the page rounding (mtl_rt.mm:205-208); wrap_view
  records nothing and its free is a Ledger no-op (mtl_ledger_test.cpp:170-181); kv_resize's grow keeps each
  buffer's own owner (window.cpp:3421 `alloc_lazy(bytes, b.owner)`). The prompt split is sound: region() places
  the region before the allocating pass (window.cpp:2969-2975, measure pass first), region_in_arena()
  (stream.cpp:771-778) tells the chunk view (wrap_view, recorded nowhere - the chunk's experts record charges
  the pages once) from the standalone allocation (Owner::scratch); standalone_region is a raw mmap, unrecorded
  as before (stream.cpp:782-793), so the scratch record is a truer count, not a double. The injection is the one
  Ledger (mem_route.hpp:159) and happens before the only Context is made (window.cpp:727 before :728; grep:
  make_unique<mtl::Context> once). Tag brace order matches types.hpp:50-55; the Owner enum carries all five
  names plus other (types.hpp:29-45); the wrap overload split is unambiguous (size_t does not convert to the
  enum-class Owner; the 2-arg call sites - tests/gemv_parity.cpp:110, tests/prompt_chain.cpp:94,
  tests/token_chain.cpp, tests/wrap_split_test.cpp - bind as before, default owner). No stale window_vram_parts
  reference (grep: comments and the doc row only; the declaration and definition are gone; the three call sites
  keep their shapes - generate.cpp:16164, 16416, 16434).
- Behaviour with the feature OFF: there is no flag - the route is observe-only and always on. Non-Metal builds
  are byte-identical: generate.cpp's #else branch unchanged (generate.cpp:559-561), the top-level CMake change
  is an additive test seat (CMakeLists.txt:516-522), and mtl_rt/mtl_ledger/window/stream/prompt_chain are
  macOS-only. In the Metal build the sizes, order and buffers are unchanged (F1's fix restored the base line;
  alloc_lazy's `allocated_` arithmetic and free_lazy's munmap size are the base's); the Monitor's figures drift
  by design - the plan's own required change, fully disclosed (REPORT open question 1, N2's fix). The standalone
  kernel programs keep the fallback Ledger (mtl_ledger.hpp:89-99), nothing lost, nothing changed.
- Locks: no nested acquire of a non-reentrant lock. note_alloc/note_free release tracked_mu before the Ledger's
  note_alloc/note_free take mu_ (mtl_ledger.hpp:128-133, 143-152); Ledger::note_alloc/note_free are leaves -
  they take mu_ and call only charge/uncharge and atomics (ledger.hpp:213-237, re-verified); mem_route's tracked
  map is a separate mutex with the same order, so no cycle between the two routes' locks. use() is a plain
  pointer store, called once at init before any thread allocates (window.cpp:727; the Q8_0 copy threads start
  after it and allocate nothing through Context - they memcpy into the pre-allocated Q8_, window.cpp:850-870).
- Threads and stdout: the route prints nothing; no new stdout/stderr line anywhere in the diff (the chunked
  wrap's stderr line is the base's); region_in_arena()'s lock-free read of region_/chunks_ matches region()'s
  existing discipline and runs on the same thread, right after region() returned (window.cpp:2931 after :2972).
- Generated file: serve/qfn_engine.py untouched - no serve/ path in the diff (git diff --name-status).
- Tests that really exercise the change: mtl_ledger_test.cpp is new and purely additive (the only test file in
  the diff - name-status); it pins the plan's two shapes (alloc -> entry with owner and bytes :103-113; free ->
  entry gone) plus owners apart, the table's five rows, alloc_lazy's logical bytes, rewrap, wrap_view, the
  degenerate shapes and the fallback-vs-injected Ledger - re-run green (below). The changed generate.cpp part
  has no runtime test (impossible off-Mac): its body was extract-verified verbatim against generate.cpp:542-562
  (diff clean, scratch/r2_mvp_body.inc vs scratch/mvp_body.inc) and recompiled in the tool's non-Linux world
  (-U__linux__ -DSAGUARO_GPU_METAL=1, the stub seats) rc 0 (scratch/r2_mvp_check.o); its runtime figures are
  the Mac's GM reconcile's job (owed 2).
- No paths outside the repo, no secrets: the diff's absolute-path and secret-like scan is clean (the only match
  is the prior review's own prose describing its scan).
- Commits: each fix one finding, named paths only (667fd491d window.cpp; a2c2a858d REPORT; 86e11a3b2 REPORT;
  cd0046741 P4-SPLIT-MAP.md; 94b3ba335 mtl_rt.mm; 7517c4233 FIX-REPORT.md - stats re-checked); no
  Co-Authored-By / Claude-Session / Assisted-by trailers in the window (scan rc 1).

## Plan conformance

The PLAN is prose; its requirements enumerated, each done (commit) at the fixed HEAD. The plan names no
PLAN-UPDATE or RCA as binding; its references (ref/DESIGN-metal-unify.md's MU-1 row, ref/MU-1-row.md,
ref/DECISIONS-ken-metal-unify.md Q4/Q8) were read and match what was built - the row's "Deleted: the
window_vram_parts hook (G:543-560)" is deleted (d2cba6293), and Q8's one-runtime merge is MU-9's, correctly
scoped out (REPORT open question 2).

| # | Plan requirement | Status |
|---|---|---|
| 1 | Route every mtl::Context allocation (dense weights, arena chunks, K/V, prompt buffers, wraps) through one thin recording hook in mtl_rt | done (4fac0c566): mtl_ledger.hpp's note_alloc/note_free/note_replace over a tracked-handle map; all four creation sites recorded; every named class tagged - dense weights stream.cpp:198, arena chunks stream.cpp:475, K/V window.cpp:695-701, prompt buffers window.cpp:2925-2935 + prompt_chain.inc:67-85, wraps window.cpp:762/2277 |
| 2 | Each lands in the Ledger with its owner | done (4fac0c566 + ee4cf7a10): tag_of (mtl_ledger.hpp:119-121), Where::unified device 0 (one pool, CTX-3); the process Ledger injected once at init (window.cpp:727) |
| 3 | metal_vram_parts reads the Ledger instead of its own sums | done (d2cba6293): generate.cpp:549-562 reads the owner rows (kv = kv + drafter, as the old sum always counted them); the window_vram_parts seam deleted; the three call sites keep their shapes (generate.cpp:16164, 16416, 16434) |
| 4 | No behaviour change: same sizes, same order, same buffers | done: F1's fix (94b3ba335) restored mtl_rt.mm:214's base shape - the sizes, the munmap size and the `allocated_` arithmetic are the base's; the Monitor's figure drift is inherent to row 3 and disclosed (REPORT open question 1) |
| 5 | Off-card only (no GPU run; CPU-only checks one at a time) | done (REPORT §3-4; FIX-REPORT; this review re-ran CPU only, one at a time) |
| 6 | Linux syntax check of the Metal host code (tools/check_non_linux.py) | done: re-run rc 0 (scratch/r2_check_non_linux.log) - but its set compiles none of mtl_rt.mm/window.cpp/stream.cpp (macOS-only), which is how F1 survived; the changed generate.cpp part was hand-verified instead (above) |
| 7 | ci-metal-configure work, if it is in the tree | not applicable: tools/check_metal_cxx.py absent from this tree (verified - the plan's "if it is in the tree" clause; REPORT open question 5 says the same) |
| 8 | Host unit test of the hook with a fake context (alloc -> Ledger entry with owner and bytes; free -> entry gone) | done (4fac0c566): engines/qfn/metal/tests/mtl_ledger_test.cpp, both shapes pinned (:103-113) plus the rest; ctest seat beside mem_ledger_test (CMakeLists.txt:516-522); re-run green (below) |
| 9 | The tools suite's names/env checks | done: re-run one at a time - test_check_env_ban 11 OK, test_config_names 29 OK, test_engine_env_names 8 OK; check_env_ban on the tree rc 0 "3125 reads, all in the allowlist (2271 pairs)" (scratch/r2_env_ban.log) - the report's exact figures (MU-1 adds no env read) |
| 10 | Note in the REPORT the Mac check owed: GM reconcile - Ledger vs phys_footprint within 256 MiB at load and after a long conversation | done (REPORT §4): load, after a 100K conversation, after a give-way, after a drop - all four of MU-1-row's card checks (ref/MU-1-row.md:1), plus the Metal-build compile and the Monitor-line comparison |
| 11 | Commit per part | done: 4fac0c566 / ee4cf7a10 / d2cba6293 (+ the report 76520811d; the fix pass one commit per finding, named paths) |
| 12 | REPORT-mu-1-metal-ledger.md | done (76520811d, extended by the N2/N3 fixes 86e11a3b2/a2c2a858d) |

Every required item is done (above); nothing is left undone or postponed by the coder; no test was changed from
answered to refused/fails and no assertion weakened (the only test change in the window is the new file -
name-status).

Rules checked: MEM-1, MEM-2 (plans/arch-next/SPEC-saguaro.md absent from this worktree - the ids as spec.lock:48-49
pins them, "pending: P2"; MU-1 implements MEM-1's one-component-knows-every-allocation for the window's buffers
and reads MEM-2's owner rows in metal_vram_parts; no pinned MEM-1/MEM-2 test file is touched by the diff).

## Verification re-run (one at a time, CPU only, logs under scratch/)

| Check | Result |
|---|---|
| mtl_ledger_test (the plan's host unit test; the ctest seat's target, rebuilt - nothing to rebuild, as N5 says - then run) | 36 checks OK, rc 0 - the report's exact count |
| ctest -R "^mtl_ledger_test$" (the seat) | 1/1 Passed (scratch/r2_ctest.log) |
| tools/check_non_linux.py . | rc 0: 32 of 33 checked, phase-2 skips mtp.cpp / pool.cpp / native_expert.cpp / generate.cpp - identical to the coder's and the prior review's logs (scratch/r2_check_non_linux.log; N3's list confirmed) |
| tools/test_check_env_ban.py | Ran 11 tests, OK |
| tools/check_env_ban.py (the tool itself on the tree) | rc 0, "3125 reads, all in the allowlist (2271 pairs)" (scratch/r2_env_ban.log) |
| tools/test_config_names.py | Ran 29 tests, OK |
| tools/test_engine_env_names.py | Ran 8 tests, OK |
| the changed metal_vram_parts body, hand-check re-run | scratch/r2_mvp_body.inc verified verbatim against generate.cpp:542-562 (diff clean); recompiled with the tool's non-Linux-world flags (-U__linux__ -DSAGUARO_GPU_METAL=1, the stub seats and include list) rc 0 (scratch/r2_mvp_check.o) |
| gen_region_map.py --check | NOT run (the plan names no region-map check); the R01/R07 anchors verified present by grep (generate.cpp:7,12,549,636; tools/gen_region_map.py:53) |

Not run (and owed - see below): the macOS Metal build, any GPU test, the engine. The full ctest suite was not
run (the plan names the modules above; the diff touches no other test or runtime source - the top-level CMake
change is one additive test target).

## GPU / Mac work owed to the manager (none run here)

1. The macOS Metal build at the fixed HEAD (the qfn-metal CI job or a Mac configure of engines/qfn/metal) - the
   compile check no tool on this box can perform; it is what would have caught F1 at mtl_rt.mm:214 and is what
   proves the fix. Watch with it REPORT §4's items: window.cpp's mem_route.hpp include under metal_compat
   (generate.cpp:1 proves the include resolves in the Metal world) and mtl_rt's new runtime/mem/include seat
   (engines/qfn/metal/CMakeLists.txt:51-52).
2. GM reconcile - MU-1's acceptance card check: Ledger vs phys_footprint within 256 MiB at load, after a 100K
   conversation, after a give-way, after a drop (REPORT §4; ref/MU-1-row.md). The report's open question 2 is
   right that the host code's routed records (the purged device copies included - N2's additions) are the first
   suspect if load comes out over; the fix (route-aware purge or a Metal-only exclusion) is MU-9/P3's, as the
   report scopes it.
3. The Monitor's VRAM line after MU-1 against the pre-MU-1 line (REPORT §4's third item) - read it with the
   now-complete drift list (REPORT open question 1, as fixed by 86e11a3b2).

## Process notes

REVIEW-RESULT.md is the only file written and the only one committed (named-path `git add`; check-ignore shows
it is not ignored at this HEAD, so no -f needed - verified via git's own resolution). No code edited; no commit
besides this one. scratch/ holds this review's logs (r2_*.log, r2_mvp_check.o, r2_mvp_body.inc, r2_*.diff)
alongside the coder's and the prior review's. No GPU, no engine, no nvidia-smi; no cd, no git stash, no
pkill -f/pgrep -f; no sub-agents; no questions asked; relative paths only; no path outside the worktree read,
listed or written (the shared gitdir was touched only through git's own commands); no git add -A; no
Co-Authored-By / Claude-Session / Assisted-by lines. tools/review_lint.py run on this file before committing.