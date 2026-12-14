# REVIEW-RESULT - faster-cold-load

**VERDICT: FIX-FIRST** - one correctness bug in the new wiring (MEDIUM-1: the prefault zeroes a re-bound
shared arena, which a peer engine may be serving from). The port itself is otherwise sound: the feature-off
path is byte-identical, the report's DOES-NOT-APPLY verdicts are corroborated by the cited code, and every
named test re-ran green here. The fix is one line; everything else is a nit or an info.

Reviewed `git diff bb4060d8ad..HEAD` (2 commits: 78a5a01a52 the code, c106061cad the report; 9 files,
+415/-4) read-only against PLAN-faster-cold-load.md and REPORT-faster-cold-load.md. No GPU touched: no CUDA/HIP
test binary, no engine, no nvidia-smi; the platform TUs were built with g++ only.

## FIX-FIRST

### MEDIUM-1  The prefault zeroes a RE-BOUND shared arena - corrupting a peer engine's live expert data

The five-argument PinnedArena constructor passes `/*fresh=*/true` unconditionally
(engines/qfn/src/core/pinned.cu:502), and `reserve()` distinguishes a newly created shared file from a
re-bound existing one (`const bool fresh = st.st_size == 0`, pinned.cu:224) but never propagates that to
`register_now`. With SAGUARO_ARENA_PREFAULT=1, the wired sites then write one zero byte per page across the
arena before the lock:

* the UMA / no-register arm prefaults the WHOLE arena (pinned.cu:528) - SAGUARO_ARENA_PIN_GIB=none or the
  engine's UMA flag, no other condition,
* the sliced/rejected-registration tail arm prefaults the unregistered tail (pinned.cu:590) - the expert
  loader always passes per-layer bounds (expert_source.cpp:6729-6735), so this is the arm a shared-file
  arena takes whenever cudaHostRegister is capped or refuses on the MAP_SHARED mapping (tail >= 8 GiB);
* (the refused-registration WHOLE-arena fallback at pinned.cu:619 needs bounds.size() < 2, which the expert
  loader never presents with a shared file - not a shared-arena path, listed for completeness.)

But a shared arena's existing bytes ARE meaningful, by design and by test:

* `--shared-expert-arena` exists to "back the resident arena with one MAP_SHARED file" shared by processes
  (engines/qfn/src/program/generate.cpp:803, help text at :1480-1482: "A small header binds an EXISTING
  backing file to the same pack"); the loader itself says such an arena "may already be in RAM for another
  engine: not checked" (expert_source.cpp:6698) and passes the file into exactly this constructor
  (expert_source.cpp:6815-6816; by_need/fill_first/deferred all require `shared_arena_file.empty()`,
  :6742/:6802/:6808, so the shared-file case always lands on the fresh=true path);
* the selftest asserts the preservation contract: the first arena writes 0x5a at offset 123 and the second
  arena over the same file must see it (engines/qfn/src/core/pinned_shared_test.cpp:31-36).

Consequence: engine B starts with SAGUARO_ARENA_PREFAULT=1 + --shared-expert-arena on a file engine A
already filled and is serving from (expert reads at inference go to these very pages); B's constructor zeroes
every page (or the tail) of the shared mapping while A reads -> silent wrong outputs or crashes in A. B's own
subsequent fill overwrites the zeros, so nothing logs an error. The `fresh` parameter's doc
(engines/qfn/include/strata/core/pinned.hpp:109-111, "the arena's bytes are not meaningful yet") is false for
a re-bound shared file, and REPORT-faster-cold-load.md does not consider the --shared-expert-arena
interaction at all.

Fix (one line, then re-run the named tests): treat a non-empty shared file as not fresh at pinned.cu:502 -
e.g. `register_now(bounds, max_pinned_bytes, /*fresh=*/shared_file.empty())`, or propagate `reserve()`'s
`fresh` (pinned.cu:224) so a newly created shared file may still prefault - and add the combination to the
owed card list (or to the switch's doc) so the manager's A/B knows the exclusion. The single-process restart
case (stale tmpfs file, no peer) is harmless either way, since this process's fill overwrites it; the peer
case is the bug.

## NITs

### NIT-1  The report's expected note string does not match the code

REPORT-faster-cold-load.md:160-162 says the arena note "must carry
`prefaulted X.X GiB on N threads (SAGUARO_ARENA_PREFAULT)`" in the card arm; the code emits
`; prefaulted %.1f GiB on %d threads before the lock (SAGUARO_ARENA_PREFAULT)` (pinned.cu:135-136). A
manager grepping the log for the report's string finds nothing. Correct the report's string (or the code's)
before the card run.

### NIT-2  prefault_writable can std::terminate on thread-creation failure

engines/qfn/src/platform/memory.cpp:299-306: if `pool.emplace_back(worker)` throws (std::system_error,
thread exhaustion), the already-created joinable threads are destroyed during unwinding -> std::terminate.
Extremely rare at arena-construction time, and it contradicts the header's "the region is left populated
whatever the outcome" (memory.hpp:41-42); a try/catch that falls back to the serial touch would close it.

### NIT-3  Report phrasing: "the three constructors pass true"

REPORT:40-41 says three constructors pass `fresh=true`; only the five-argument constructor does
(pinned.cu:502) - the (bytes, slice) overload delegates to it (:485-487), and the ByNeed constructor does
not go through register_now at all (it prefaults its holes directly, :712-714). Cosmetic.

## INFO

* **The nvcc compile claim is not reproducible in this container** (no nvcc on PATH); accepted as stated in
  REPORT §3.2. The pinned.cu change was reviewed by reading; the changed platform TUs compile warning-clean
  under g++ -std=c++20 -Wall -Wextra apart from the PRE-EXISTING `-Wparentheses` pattern at
  memory_test.cpp:190 (the `!(...) | fail` form predates the diff; the diff only appended `| fail_pref`).
* **The pinned.cu wiring has no off-card test** (switch parsing, the `fresh` gating, the 8 GiB floor
  pinned.cu:111/:131, the four call sites, the register_slices skip at :757-758) - inherent (CUDA types),
  disclosed in the report, and the owed card tests cover it. The card list should additionally gain a
  shared-arena arm once MEDIUM-1 is fixed (or the exclusion documented).
* **Env-switch style is consistent**: `arena_prefault_on` accepts a leading '1' (pinned.cu:113-118), the
  same shape as SAGUARO_PARALLEL_LOAD's reader (expert_source.cpp:6500-6502).
* The report's open question 3 (the Linux experts.bin fallback passing `threads` where the decision computed
  `readers`, expert_source.cpp:6839 vs :6936, and load_experts_direct being Windows-only, pinned.hpp:182-183)
  is real as described and correctly flagged-not-taken; out of this plan's scope.

## Verified clean (evidence)

* **Feature OFF is byte-identical.** Every new statement is gated on `arena_prefault_on()` or the `fresh`
  flag (pinned.cu:130-131); with the switch off `prefault_before_lock` returns before touching `note`
  (:131), `register_filled` keeps its old behaviour through the defaulted parameter
  (pinned.hpp:111, pinned.cu:517), memory.cpp only adds a function, and the ByNeed/Deferred/FillFirst paths
  are otherwise unchanged. serve/qfn_engine.py and engines/qfn/serve/server.py are untouched (diff stat) -
  the generated-file rule is moot, and serve/env_switches.py's +2 lines are generator output, re-verified
  with `tools/gen_env_switch_table.py --check` -> rc 0 here.
* **Locks / threads / stdout.** prefault_writable takes no locks (no nested-acquire surface), its threads
  only write memory and print nothing (no interleaving), and all are joined (memory.cpp:305). The
  register_slices skip comment (pinned.cu:757-758) is correct: that thread runs beside the fill's readers.
* **Tests really exercise the change, and all named runs reproduce here, one at a time, CPU-only:**
  standalone g++ build of memory.cpp+memory_test.cpp - the prefault cases PASS (4/1/64-thread paths: bytes
  zero, mincore 0-of-16384 resident before -> all resident after, null/zero no-ops safe); the module's
  standing lock_resident check fails on this container's 8 MiB RLIMIT_MEMLOCK and the failure is PRE-EXISTING
  - verified by building bb4060d8ad's untouched memory.cpp+memory_test.cpp pair the same way (identical
  failure, identical line). tools.test_repeatable_switches 5 OK (the two new switches NEUTRAL, lists clean).
  serve.test_legacy_env_warn 13 OK. tools.test_settings_doc 5 OK. tools.check_hip_compat rc 0 (the tool's
  SyntaxWarning is pre-existing).
* **The report's verdicts are corroborated by the cited code.** (1.2) No single >= 16 GiB read unit exists
  to split: the GGUF bulk load runs per layer on `readers` (expert_source.cpp:6839), the runtime O_DIRECT
  tier is batched, and the 26.8 GiB PLE table (direct_file.hpp:3) is read row by row. (1.3) ple_reader
  delegates: `DirectFile file` member (ple_reader.cpp:109), every read through `file.submit`
  (ple_reader.cpp:166), O_DIRECT open (direct_file.cpp:313), a 16-thread pread pool
  (direct_file.cpp:319-320, SAGUARO_IO_THREADS), F_NOCACHE on macOS (:311), FILE_FLAG_NO_BUFFERING on
  Windows - the plan's "PLE reader has NO O_DIRECT" premise does not hold on this tree, and the
  DOES-NOT-APPLY/ALREADY-HAVE verdict with the ranking-correction note is the right call.
* **Attribution**: NOTICE.md credits ikawrakow/ik_llama.cpp PR #3096 (3fb19c50e710, MIT, ggml authors),
  states no upstream code was copied, and records the second half's absence - per the plan's credit rule.
* **Hygiene**: no paths outside the repo and no secrets in the diff; the added-files list matches REPORT §2
  exactly (8 code/doc files + the report); nothing under scratch/ is committed; no attribution trailers.
* **The owed card tests** (REPORT §4: the prefault A/B on a serial-lock arm - SAGUARO_ARENA_PIN_GIB=4 sliced
  tail or =none UMA, =0 vs =1, optional width, cold start, server-ready + the note line, bar = equal-or-better
  ready and greedy 8/8 IDENTICAL; the feature-off no-op check; the §9-item-5 repro with the prefault-only
  correction) are the right shape and bar; they stand, with NIT-1's string fix and MEDIUM-1's shared-arena
  exclusion (or arm) added.

REVIEW-RESULT.md is the only file written and committed (named-path force-add past the shared info/exclude,
the house way). No GPU, no engine, no full suite; no sub-agents; no questions asked; relative paths only, no
cd, no git stash, no git add -A; scratch under scratch/review-fcl/.