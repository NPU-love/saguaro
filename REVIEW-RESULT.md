# REVIEW-RESULT.md - paul-kv-180k review (local agent, CPU-only)

MERGE-WITH-NITS

Read-only review of `git diff 6cc7533799f8e727ee31e25e56816ea9e6c7676c..HEAD` (4 commits, 7 files, +837/-5:
CHANGELOG.md, REPORT-paul-kv-180k.md, engines/qfn/CMakeLists.txt, engines/qfn/include/strata/core/kv_ctx_guarantee.hpp
new, engines/qfn/src/core/kv_ctx_guarantee_test.cpp new, engines/qfn/src/program/generate.cpp, serve/test_paul_kv_180k.py
new) against PLAN-paul-kv-180k.md and REPORT-paul-kv-180k.md. No GPU, no engine, no nvidia-smi here; the card checks
are the manager's (listed at the end). Verdict rationale: all four plan items done, nothing deferred, no test changed
from "answered" to "refused", no correctness bug found; three nits below, none blocking.

## Findings by severity

### No correctness bugs found

The two changes are small and land where the report says:

- The relief's deep give: `free_to_driver`'s new `deep` parameter (engines/qfn/src/program/generate.cpp:17861);
  the deep branch gives the whole shortfall to floor 0 (`:17865-17866`), the routine branch's condition is verbatim
  the old one (`:17867-17869`), `give_floor = 128` untouched (`:17070`); only the `vram_relief` hook passes the
  4th argument (`:24534`, `deep = mine`, the serve thread) - the other three call sites (`:18038`, `:18116`,
  `:18170`) keep the default `false`, so every non-relief caller is byte-for-byte the old behaviour, and a non-serve
  thread keeps the spare-only shape exactly as before (`mine` false -> `quiet` false -> `deep` false).
- The CTX-3 load guarantee: the block at generate.cpp:7662-7701 runs after the sessions' copies are sized (the
  `KV streaming:` line at :7646-7660 and the start-step pins at :7631-7644 precede it) and before anything serves;
  `qsa_kv_host_reserved_bytes` / `qsa_kv_host_bytes` are the engine's own counters (engines/qfn/src/core/layer.cpp:2695-2696);
  `detail::HostMemory` / `host_available_memory` exist with `.available` / `.commit` (engines/qfn/include/strata/core/expert_source.hpp:89-100);
  `SAGUARO_KV_HOST_MIB` is a real cap with matching semantics (engines/qfn/src/core/layer.cpp:808-812); the refusal
  is `return 1` with the numbers and the context the box holds (:7687-7695), the guarantee line on fit (:7697-7700).
  The expert tier is sized after, counting the committed K/V (generate.cpp:7941-7943) - K/V first, caches second, as claimed.

### NIT-1 (minor, conservative arithmetic): the load check double-counts the already-pinned start step

engines/qfn/src/program/generate.cpp:7676 + engines/qfn/include/strata/core/kv_ctx_guarantee.hpp:79: the verdict
requires `reserved <= room`, but `room` comes from a MemAvailable reading taken AFTER the load pinned the elastic
start steps (generate.cpp:7631-7644), so the pinned `backed` (~0.33 GiB per holder) is counted twice - the extra
growth the conversation still needs is `reserved - backed`. Same for `ctx_fits` (counts a context from zero, ignoring
what is already pinned). The direction is safe (it can only reject a config that would fit at the margin, never
promise more than the box holds - and a load rejection with numbers is what CTX-3 allows), and Paul's shapes get the
same verdict either way (1 holder at 1M: 10.31 vs 16.71 GiB; the pair: 20.62 vs 16.71). Worth a future tightening;
not a blocker. The C++ test and the Python mirror encode the same (conservative) arithmetic, so both would need the
change together.

### NIT-2 (trivial): `std::atoll(v) << 20` can overflow

engines/qfn/src/program/generate.cpp:7683: a `SAGUARO_KV_HOST_MIB` above ~2^43 overflows the shift (UB); garbage
parses to 0 and is skipped, negative is excluded by the `> 0` test. Cosmetic; the cap is an operator knob in MiB.

### NIT-3 (informational for the manager, not a defect): Paul's server may now refuse to START

The guarantee prices every configured conversation holder's whole-context reserve (solo session + batch slots +
drafters, through `qsa_kv_host_reserved_bytes`). On Paul's ~20.71 GiB box, a config with TWO OR MORE holders at
`--max-context 1048576` now exits 1 at load where v1.3.10-rc1 started and served single conversations (the pair's
20.62 GiB of K/V cannot fit). That is exactly the binding rule the plan mandates (item 3: the LOAD rejects the
config with numbers, never a request), and REPORT-paul-kv-180k.md:230-235 (card check step 2) tells the manager to
record which of the two outcomes occurs - flagged here so the manager is not surprised when Paul's production start
must lower `--max-context` or the conversations at once.

### Checks that came out clean (with evidence)

- **Feature-OFF / unchanged paths**: see above - the only behaviour changes are the fix's own (the serve thread's
  relief giving deeper, quiet or not - disclosed at REPORT:150-152 - and the new load lines/rejection). The quiet
  serve-thread relief now also gives to 0 instead of `give_floor`; over-give self-corrects via the settles
  (generate.cpp:17543's comment) and giving to 0 mid-flight is the established pattern since paul-kv-giveway-164k.
- **Locks / threads**: no new lock acquisition anywhere in the diff. `vram_relief` copies the callback under
  `g_relief_mu` and invokes it OUTSIDE the lock (engines/qfn/src/core/layer.cpp:1768-1775); `free_to_driver` ->
  `give` -> `apply_pending`/`give_body` (generate.cpp:17468-17471) is the same function and guard the routine path
  already used, and the deep give runs on the serve thread - the same thread the admission fits give from mid-flight.
  No nested acquire of a non-reentrant lock found.
- **stdout interleaving**: both new load lines go to stderr before READY; the stdout INFO/READY protocol and the
  request lines are untouched; `give()`'s stderr line is pre-existing.
- **Generated file**: `serve/qfn_engine.py` is NOT in the diff (untouched - the generator rule never engaged).
  The report's stale-instruction note is accurate: `engines/qfn/serve/server.py` and
  `tools/saguaro/extract_qfn_engine.py` do not exist; commit `3b064de7d9` ("serve/qfn_engine.py is the source")
  verified in history.
- **Driver behaviour claim**: verified in the real source - an exit 1 with the engine's own log lines is not a
  transient start failure (`transient_start_failure`, serve/qfn_engine.py:582-601: the no-lines arm requires
  `rc != 1` and no engine lines; the retry gate at :1239), so `EngineDied` (:329) carries the log tail
  (`start_log_tail`, "the engine log's last lines", :482/:535) and the start is not retried. The fake-engine tests
  pin exactly this and pass against the real `qfn_engine.py`.
- **Tests exercise the change**: `kv_ctx_guarantee_test.cpp` runs the real header - rebuilt and run here: 23 checks
  OK (`g++ -std=c++20 -I engines/qfn/include`). `serve/test_paul_kv_180k.py` re-run here: 13 tests OK - its Python
  mirror of the header arithmetic agrees with the C++ figures on every case I compared, and the source pins match
  the tree. The relief's deep-give branch itself is pinned only by source strings (an engine-side behaviour no CPU
  test can run without the engine) - the house pattern for generate.cpp changes; the manager's card check covers
  the behaviour (REPORT:198-223).
- **No test changed from "answered" to "refused", no weakened assertion**: the diff touches no existing test file;
  the adjacent modules re-run here, one at a time: `serve.test_paul_kv_giveway` 16 OK, `serve.test_batch_admit_fallback`
  14 OK.
- **generate.cpp compiles (syntax)**: re-run here: `g++ -fsyntax-only -std=c++20 -Wall -Wextra -DSAGUARO_HAVE_DFLASH2
  -DSTRATA_VERSION='"0.0.0"'` with the scratch CUDA stub (scratch/paul-kv-180k/stub/) - clean, zero warnings. (The
  report's command line omits the STRATA_VERSION define; with it the claim holds as stated.)
- **Report line citations spot-verified against the final tree**: generate.cpp:17070 (give_floor), :17861/:17866/
  :17868 (free_to_driver/deep/routine), :24514/:24534 (the relief hook and its return), :15945 (the INFO
  kv_bytes_token line), :7973 (the 20.71 GiB comment), :7941-7943 (the resident budget cap counting the committed
  K/V), :25462-25467 (the two request-time refusals); layer.cpp:684-700 (SAGUARO_KV_HOST_ELASTIC), :705-712
  (SAGUARO_KV_RESIDENT_ELASTIC), :2806 (kRopeBase), :1583 (kv_per_slot); kv_stream.hpp:1-20, :66 (KvStreamMap),
  :87 (kv_stream_map_bytes); qfn_engine.py:582. All present and say what the report says.
- **Item 1's arithmetic reproduced**: re-ran scratch/paul-kv-180k/budget.py and budget2.py here - every figure in
  REPORT section 1 reproduces from the tree's own constants (23.02 GiB weights, 1.31/21.71 split, 10 of 40 QSA
  layers, 10560 B/token, 330 MiB window, 20.3 GiB give-way room, 1285 B/cell, 221 MiB at 180268, the three tiers).
- **No paths outside the repo, no secrets** in the committed code: the load block reads /proc/meminfo through the
  pre-existing helper and env vars only; the tests write only under `tempfile` at runtime; no credentials, no
  absolute paths beyond the sanctioned venv python in the report's commands.
- **CMake registration** follows the `kv_host_growth_test` pattern (engines/qfn/CMakeLists.txt:278-283, inside
  `SAGUARO_BUILD_CONVERSATION_TESTS`).
- **Commits**: 4, each named-path; zero attribution lines (grep over the range's messages: 0 Co-Authored/Assisted-by/
  Claude-Session); the tree is clean (nothing uncommitted); PLAN/REVIEW-BRIEF/ref/ untracked, REPORT tracked past
  the shared exclude (the house way).

## Plan conformance (binding)

The plan names `./ref/RCA-paul-164k-20261215.md` for the BINDING RULE only (Ken, SPEC CTX-1/CTX-3). The RCA's
correction plan assigns items A-C and E to the earlier job paul-kv-giveway-164k and D and F to the manager
(ref/RCA-paul-164k-20261215.md:57) - not to this plan; this plan's required items are its own four. No
PLAN-UPDATE exists (none on disk, none in the diff). For each numbered item:

| item | state | evidence |
|---|---|---|
| 1. The budget on that card from the code + Paul's numbers, arithmetic shown | DONE (872ee1d4cc) | REPORT section 1; arithmetic re-run and reproduced in this review (above); the scratch scripts exist under scratch/paul-kv-180k/ (untracked, as the report says) |
| 2. Where K/V beyond VRAM can live today (file:line) + why not used | DONE (872ee1d4cc) | REPORT section 2; every citation spot-verified (above); the "it was - the K/V never refused; the give-way for the VRAM-side arrays was" answer is backed by the code (the quiet gate at generate.cpp:24516-24521 before this diff) |
| 3. Fix: K/V spills automatically past VRAM, no refusal; RAM shortfall rejects the CONFIG at load with numbers (CTX-3), never a request | DONE (f4189040cb) | the relief's deep give + the load guarantee, both verified in the tree and pinned by tests re-run here; the driver needed no change (verified: EngineDied-not-retry is existing behaviour, qfn_engine.py:582-601/:1239) |
| 4. CPU tests with fakes; the exact card check for the manager; REPORT maps 1-4 + "Rules checked"; no GPU | DONE (0c998bb197, 872ee1d4cc) | serve/test_paul_kv_180k.py 13 OK re-run here; kv_ctx_guarantee_test 23 OK rebuilt and run here; adjacent modules re-run (16 OK, 14 OK); REPORT section 4 carries the 7-step card check; the "Rules checked" section is in the report |

Nothing missing, nothing deferred by the coder. No required item left to a later pass.

## GPU tests owed to the manager (none run here)

From REPORT-paul-kv-180k.md:198-223, on Paul GPU 1: (1) build with Paul's toolkit + deploy + engine_stamp check;
(2) start with Paul's exact config - expect either the "guaranteed at load" line or the CTX-3 rejection with numbers
and exit 1 (NIT-3 above: with two or more holders at 1M on his box, the rejection is the expected outcome);
(3) 200K conversation - finish=stop, recall intact, no ERR (slower tokens during the read are expected);
(4) 400K conversation - same; (5) save + restore both, continue - no refusal; (6) the negative CTX-3 check - exit 1
with the numbers, driver reports EngineDied once, no retry, not EngineOutOfVram; (7) one nvidia-smi look during the
400K read - the follow pools' ~490 MiB appears as the cache's slots give. The engine was syntax-checked here, never
compiled (no nvcc on this host) - the manager's build is the first real compile.

Rules checked: CTX-1, CTX-3 (the SPEC rule ids the plan names; plans/arch-next/SPEC-saguaro.md and
tools/review_lint.py are not on this branch - verified absent, so the lint could not be run here and this review is
written to its shape: verdict line first, findings by severity with file:line, the conformance table, this line).

Process: read-only review - REVIEW-RESULT.md is the only file written (committed past the shared exclude's line
naming it, the house way); no code edited, nothing else staged or committed; no GPU, no engine, no nvidia-smi; no
sub-agents; relative paths only (the sanctioned /opt/llm/saguaro/.venv/bin/python the one absolute path); test
modules run one at a time; temp files and outputs under scratch/review-paul-kv-180k/; no cd, no git stash, no
git add -A; no attribution lines.