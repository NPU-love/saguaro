# REVIEW-RESULT.md - mu-1-metal-ledger (local agent review, read-only)

VERDICT: FIX-FIRST

Review of `git diff ba4dc3f9bb7b83bda264738a753e92c64870262a..HEAD` (base ba4dc3f9b = 1.4.0-beta.9, ancestor
verified) against PLAN-mu-1-metal-ledger.md and REPORT-mu-1-metal-ledger.md. Four commits: 4fac0c566 (step 1,
the route + the host unit test), ee4cf7a10 (step 2, the owners), d2cba6293 (step 3, the reader + the seam's
deletion), 76520811d (the report); 12 files +665/-101. Every load-bearing claim re-verified first-hand at the
source; the plan-named checks re-run one at a time, CPU only (no GPU binary, no engine, no nvidia-smi); temp
output under scratch/; relative paths only; worktree-contained. One blocker (F1, a compile-breaking regression
in the file only macOS compiles - every tool on this box skips it, which is how it survived); the rest are
nits/info. No code edited by this review.

## F1 - BLOCKER: mtl_rt.mm's free_lazy no longer compiles (undeclared `bytes`); the Mac build breaks

engines/qfn/metal/src/mtl_rt.mm:214, `Context::free_lazy`:

    const size_t pg = 16384, sz = (bytes + pg - 1) / pg * pg;

Step 1 (4fac0c566) changed this line's `b.bytes` to a bare `bytes` (the diff hunk: `-  ... (b.bytes + pg - 1) ...`
/ `+  ... (bytes + pg - 1) ...`). No `bytes` resolves in scope: `Context`'s only members are `impl_` and
`allocated_` (mtl_rt.h:147-151), namespace `mtl` and global scope declare no `bytes` (grep over the include
closure: mtl_rt.h, mtl_ledger.hpp, saguaro/mem/{backend,types,ledger}.hpp, resource_path.h - every `bytes` is a
struct member of an unrelated type), and no `#define bytes` exists. Any C++ compiler: "use of undeclared
identifier 'bytes'" - a hard error.

Why nothing on this box caught it: mtl_rt.mm is Objective-C++, compiled only by the metal project on macOS
(engines/qfn/metal/CMakeLists.txt:18 `if(NOT APPLE) FATAL_ERROR`, :48 `add_library(mtl_rt STATIC src/mtl_rt.mm
...)`). check_non_linux.py's set is the shared host sources (SAGUARO_METAL_HOST_SOURCES, CMakeLists.txt:132-156
- no metal/src file), window.cpp/stream.cpp are the engine GLOB (macOS only), and the report itself leaves "the
Metal build compiles" owed (REPORT §4). The plan's host unit test cannot see it either: its fake context
re-implements the route's half by hand and its `free_lazy` is a bare `free(b)` (mtl_ledger_test.cpp:75) - the
munmap size the broken line computes is not modelled (N5).

Why it matters beyond compile: `free_lazy` is on the live K/V path - kv_resize's `re` lambda calls it on every
resize (window.cpp:3424), i.e. every conversation growth. The fix is the one word `b.` back at mtl_rt.mm:214
(`sz = (b.bytes + pg - 1) / pg * pg;` - the base's shape, which pairs with alloc_lazy's logical-bytes record:
free() un-records the logical bytes at mtl_rt.mm:288-289 while munmap needs the page rounding of `b.bytes`).
This is also the plan's "No behaviour change: same sizes, same order, same buffers" (conformance row 4): as it
stands the Metal engine does not build at all.

## Nits and info

- N1 (nit, comment): window.cpp:3578-3581's ctx_figures comment now says `held`/`per_slot` are "the Ledger's kv
  and drafter rows counted per slot", but the body still sums the slots' own buffers directly (window.cpp:3588-3596,
  unchanged). The figures are the same numbers the Ledger carries, but the comment describes a read that does not
  happen - reword to "the same buffers the Ledger's kv and drafter rows count".
- N2 (disclosure gap, info): REPORT open question 1's "figures drift" list (REPORT:93-96) names the drafter's
  weight buffers and the prompt count, but omits the largest weights-row term: the host code's routed device
  copies. On Metal the shared host still uploads them (spec.weights_mapped_own_residency is false in production -
  set true only in tests/mu7_host_residency_test.cpp:60,91) under Scope Owner::weights (weights.cpp:187), the
  routed cudaMalloc records them Where::unified (mem_route.hpp:69-74 kRouteUnified, metal_compat
  cuda_runtime.h:112), and purge_device_allocations (gpu/runtime.cpp:327-339) frees them without un-recording
  (open question 2 states the mechanism) - so generate.cpp:555's `weights` now carries the purged copies too,
  and the Monitor line shows them. Open question 2 frames this as a reconcile suspect only; the Monitor's own
  line is affected the same way. Also unlisted: plekw_ (window.cpp:893) and the dense buffer (stream.cpp:198) in
  the weights row; the MTP prefill embedding rows (window.cpp:2712) in the prompt row; the pool row's smap term
  (stream.cpp:482) and the shape difference between the old arena_live_ (stream.h:55, original minus retired)
  and the Ledger's current chunk bytes after give-way/grow_back rewraps. All are truer counts, all disclosed in
  kind by open question 2's "the host's ... records too" - the list just undersells them; the Mac's GM reconcile
  (MU-1's acceptance) will see them first, as the report itself predicts.
- N3 (info): REPORT §3 (REPORT:67) says check_non_linux "1 skipped" and names the generate.cpp and pool.cpp
  phase-2 skips but not native_expert.cpp's (my re-run's log names four phase-2 skips: mtp.cpp, pool.cpp,
  native_expert.cpp, generate.cpp - scratch/review_check_non_linux.log:1,3,4,11,12; identical to the coder's).
- N4 (info): docs/dev/P4-SPLIT-MAP.md:152's R07 row still names the deleted `window_vram_parts` hook and the
  stale 526-572 range. gen_region_map.py's manifest anchor for R07 is `metal_vram_parts` (func), which still
  resolves (generate.cpp:549; R01's `strata::metal_engine` literal at generate.cpp:7,12), so the report's
  `--check` rc 0 claim is consistent - I verified the anchors by grep, not by running the tool (the plan names
  no region-map check). The doc row is descriptive; the plan requires no doc update.
- N5 (info): the test's fake context (mtl_ledger_test.cpp:28-82) re-implements mtl_rt.mm's call sequence by
  hand, so it pins the hook's contract (the plan's two shapes, owners, table, alloc_lazy's logical bytes,
  rewrap, wrap_view, degenerate) but structurally cannot catch .mm-only errors - F1 is the proof (the fake's
  free_lazy does not model the munmap size at all). As the plan intended ("a host unit test of the hook with a
  fake context"); noted so the manager reads the 36 green checks as hook coverage, not engine coverage.

## The checks the brief names, with evidence

- Correctness bugs: F1 above. Everything else in the diff verified clean: every MTLBuffer creation in mtl_rt
  rides a recorded path (newBufferWith* only at mtl_rt.mm:180 alloc, :222 wrap, :240 wrap_view - unrecorded by
  design, :267 chunked wrap; no direct newBufferWith in the engine tree - grep); frees un-record BEFORE the
  release (mtl_rt.mm:288-289, the mem_route F2 shape); rewrap moves the bytes under the same owner
  (mtl_rt.mm:302-308, capturing b.owner first); alloc_lazy counts the logical bytes not the page rounding
  (mtl_rt.mm:205-208, note_replace over the wrap's record); wrap_view's free is a Ledger no-op (untracked
  handle; pinned by mtl_ledger_test.cpp:170-181); kv_resize's grow keeps each buffer's own owner (window.cpp:3422
  `alloc_lazy(bytes, b.owner)`); the prompt's arena-vs-standalone split is sound - region() places the region
  before the allocating pass (window.cpp:2971-2975) and region_in_arena() (stream.cpp:769-778) tells the chunk
  view (wrap_view, recorded nowhere, pages charged once by the chunk's experts record) from the standalone
  allocation (Owner::scratch) - its lock-free read of region_/chunks_ matches region()'s existing discipline;
  the injection is the one Ledger and happens before the only Context is made (window.cpp:727 before :728;
  grep: make_unique<mtl::Context> exists once); the Tag brace order matches types.hpp:50-55; the wrap overload
  split is unambiguous (size_t does not convert to the enum-class Owner; the 2-arg and 3-arg-size_t call sites -
  tests/gemv_parity.cpp:110, tests/prompt_chain.cpp:94, tests/token_chain.cpp:101, tests/wrap_split_test.cpp:43 -
  bind as before); no stale reference to the deleted seam (grep: window_vram_parts survives only in comments and
  the N4 doc row).
- Behaviour with the feature OFF: there is no flag - the route is observe-only and always on. Non-Metal builds
  are byte-identical: generate.cpp's #else branch unchanged (generate.cpp:559-560), the top-level CMake change
  is an additive test seat (CMakeLists.txt:516-522), and mtl_rt/mtl_ledger/window/stream/prompt_chain are
  macOS-only. In the Metal build the sizes, order and buffers are unchanged except F1 (which breaks the build
  outright) and the Monitor's figures (the plan's own required change, disclosed - N2). The standalone kernel
  programs keep the fallback Ledger, nothing lost, nothing changed (mtl_ledger.hpp:89-99).
- Locks: no nested acquire of a non-reentrant lock. note_alloc/note_free release tracked_mu before the Ledger's
  note_alloc/note_free take mu_ (mtl_ledger.hpp:128-133, 143-152); Ledger::mu_ is a leaf (ledger.hpp:213-237
  take it and call nothing back); mem_route's tracked map is a separate mutex with the same order, so no cycle
  between the two routes' locks. use() is a plain pointer store, called once at init before any thread allocates
  (window.cpp:727).
- Threads and stdout: the route prints nothing; no new stdout/stderr line anywhere in the diff; the Q8_0 copy
  threads (window.cpp:849 onward) memcpy into the pre-allocated buffer and allocate nothing through Context.
- Generated file: serve/qfn_engine.py untouched - the diff's 12 files include no serve/ path (git diff --stat).
- Tests that really exercise the change: mtl_ledger_test.cpp is new and purely additive (no existing test
  changed or weakened - diff stat); it pins the plan's two shapes (alloc -> entry with owner and bytes
  :103-113; free -> entry gone) plus owners apart, the table's five rows, alloc_lazy's logical bytes, rewrap,
  wrap_view, the degenerate shapes and the fallback-vs-injected Ledger - re-run green (below). The changed
  generate.cpp part has no runtime test (impossible off-Mac) - its body was compile-verified by hand, which I
  re-ran (below); its runtime figures are the Mac's GM reconcile's job (owed, listed).
- No paths outside the repo, no secrets: the diff carries only repo-relative paths and ref/ citations; a scan of
  the full diff for absolute paths (/data/, /tmp/, /opt/, /home/) and secret-like strings is clean.
- Commits: three work commits + the report, matching the report's structure; no Co-Authored-By / Claude-Session /
  Assisted-by / Signed-off-by trailers (scan rc 1, no matches).

## Plan conformance

The PLAN is prose; its requirements enumerated, each done (commit) or missing:

| # | Plan requirement | Status |
|---|---|---|
| 1 | Route every mtl::Context allocation (dense weights, arena chunks, K/V, prompt buffers, wraps) through one thin recording hook in mtl_rt | done (4fac0c566): mtl_ledger.hpp's note_alloc/note_free/note_replace over a tracked-handle map; all four creation sites recorded; every named class tagged - dense weights stream.cpp:198, arena chunks stream.cpp:475, K/V window.cpp:695-701, prompt buffers window.cpp:2928-2933 + prompt_chain.inc:68-85, wraps window.cpp:762/2277 |
| 2 | Each lands in the Ledger with its owner | done (4fac0c566 + ee4cf7a10): tag_of (mtl_ledger.hpp:119-121), Where::unified device 0 (one pool, CTX-3); the process Ledger injected once at init (window.cpp:727) |
| 3 | metal_vram_parts reads the Ledger instead of its own sums | done (d2cba6293): generate.cpp:549-561 reads the owner rows (kv = kv + drafter, as the old sum always counted them); the window_vram_parts seam deleted (declaration and definition gone; the three call sites keep their shapes: generate.cpp:16164, 16416, 16434) |
| 4 | No behaviour change: same sizes, same order, same buffers | missing (F1): mtl_rt.mm:214's undeclared `bytes` breaks the macOS compile of mtl_rt - the Metal engine does not build; free_lazy is the live K/V-resize path (window.cpp:3424). The Monitor's figure drift is inherent to row 3 and disclosed (N2), not this row's failure |
| 5 | Off-card only (no GPU run; CPU-only checks one at a time) | done (REPORT §3-4; this review re-ran CPU only) |
| 6 | Linux syntax check of the Metal host code (tools/check_non_linux.py) | done: re-run rc 0 (scratch/review_check_non_linux.log) - but its set compiles none of mtl_rt.mm/window.cpp/stream.cpp (macOS-only), so it could not catch row 4's bug |
| 7 | ci-metal-configure work, if it is in the tree | not applicable: tools/check_metal_cxx.py absent from this tree (verified - the plan's "if it is in the tree" clause; REPORT open question 5 says the same) |
| 8 | Host unit test of the hook with a fake context (alloc -> Ledger entry with owner and bytes; free -> entry gone) | done (4fac0c566): engines/qfn/metal/tests/mtl_ledger_test.cpp, both shapes pinned (:103-113) plus the rest (N5); ctest seat beside mem_ledger_test (CMakeLists.txt:516-522) |
| 9 | The tools suite's names/env checks | done: re-run one at a time - test_check_env_ban 11 OK, test_config_names 29 OK, test_engine_env_names 8 OK; check_env_ban on the tree rc 0 "3125 reads, all in the allowlist (2271 pairs)" - the report's exact figures (MU-1 adds no env read) |
| 10 | Note in the REPORT the Mac check owed: GM reconcile - Ledger vs phys_footprint within 256 MiB at load and after a long conversation | done (REPORT §4): load, after a 100K conversation, after a give-way, after a drop - all four of MU-1-row's card checks (ref/MU-1-row.md), plus the Metal-build compile and the Monitor-line comparison |
| 11 | Commit per part | done: 4fac0c566 / ee4cf7a10 / d2cba6293 (+ the report 76520811d); named files per commit (step 1's stat re-checked) |
| 12 | REPORT-mu-1-metal-ledger.md | done (76520811d) |

Row 4 missing (a required item, and a correctness bug on top) makes the verdict FIX-FIRST whatever else passes.
No test was changed from answered to refused/fails and no assertion weakened (the only test change is the new
file). No PLAN-UPDATE / RCA is named by the plan; its references (ref/DESIGN-metal-unify.md §6's MU-1 row,
ref/MU-1-row.md, ref/DECISIONS-ken-metal-unify.md Q8) were read and match what was built - the row's "Deleted:
the window_vram_parts hook (G:543-560)" is deleted (d2cba6293).

Rules checked: MEM-1, MEM-2 (plans/arch-next/SPEC-saguaro.md absent from this worktree - ids as spec.lock:48-49
pins them, "pending: P2"; MU-1 implements MEM-1's one-component-knows-every-allocation for the window's buffers
and reads MEM-2's owner rows in metal_vram_parts; the pinned MEM-1/MEM-2 test files are untouched by the diff).

## Verification re-run (one at a time, CPU only, logs under scratch/)

| Check | Result |
|---|---|
| mtl_ledger_test (the plan's host unit test; rebuilt via the ctest seat's target, then run directly) | 36 checks OK, rc 0 - the report's exact count |
| ctest -R "^mtl_ledger_test$" (the seat) | 1/1 Passed |
| tools/check_non_linux.py . | rc 0: 32 of 33 checked, phase-2 skips mtp.cpp / pool.cpp / native_expert.cpp / generate.cpp (scratch/review_check_non_linux.log; identical to the coder's log, N3) |
| tools/test_check_env_ban.py | Ran 11 tests, OK |
| tools/test_check_env_ban (the tool itself on the tree) | rc 0, "3125 reads, all in the allowlist (2271 pairs)" (scratch/review_env_ban.log) |
| tools/test_config_names.py | Ran 29 tests, OK |
| tools/test_engine_env_names.py | Ran 8 tests, OK |
| the changed metal_vram_parts body, hand-check re-run | scratch/mvp_body.inc verified verbatim against generate.cpp:539-562; recompiled with the tool's non-Linux-world flags (-U__linux__ -DSAGUARO_GPU_METAL=1, the stub seats) rc 0 (scratch/review_mvp_check.o) |
| gen_region_map.py --check | NOT run (the plan names no region-map check); the R01/R07 anchors verified present by grep (N4) |

Not run (and owed - see below): the macOS Metal build, any GPU test, the engine. The full ctest suite was not
run (the plan names the modules above; the diff touches no other test or runtime source - the top-level CMake
change is one additive test target).

## GPU / Mac work owed to the manager (none run here)

1. The macOS Metal build at the fixed HEAD (the qfn-metal CI job or a Mac configure of engines/qfn/metal) - the
   compile check F1 breaks; it would have caught F1 at mtl_rt.mm:214 before merge. Watch the report's §4 items
   with it: window.cpp's new mem_route.hpp include under metal_compat and mtl_rt's new runtime/mem/include seat.
2. GM reconcile - MU-1's acceptance card check: Ledger vs phys_footprint within 256 MiB at load, after a 100K
   conversation, after a give-way, after a drop (REPORT §4; ref/MU-1-row.md). The report's open question 2 is
   right that the host code's routed records (purged device copies included, N2) are the first suspect if load
   comes out over; the fix (route-aware purge or a Metal-only exclusion) is MU-9/P3's, as the report scopes it.
3. The Monitor's VRAM line after MU-1 against the pre-MU-1 line (REPORT §4's third item) - read the drift list
   with N2's additions (the weights row's host purged copies, plekw_, the dense buffer; the prompt row's MTP
   embedding rows; the pool row's smap and retired-slot shape).

## Process notes

REVIEW-RESULT.md is the only file written, and the only one committed (named-path `git add -f` - the shared
gitdir's exclude lists REVIEW-RESULT.md, checked via `git check-ignore`, git's own resolution of the worktree's
gitdir; the house pattern for reviews). No code edited; no commit besides this one. scratch/ holds this review's
logs (review_check_non_linux.log, review_env_ban.log, review_mvp_check.o) alongside the coder's. No GPU, no
engine, no nvidia-smi; no cd, no git stash, no pkill -f/pgrep -f; no sub-agents; no questions asked; relative
paths only; no path outside the worktree read, listed or written; no git add -A; no Co-Authored-By /
Claude-Session / Assisted-by lines.