MERGE-WITH-NITS

# REVIEW-RESULT - paul-oom-140b6 (local agent, read-only; REVIEW-RESULT.md is the only file written)

Reviewed `git diff b793d8b6e..HEAD` (v1.4.0-beta.7..HEAD: de0c8207d, d4f2180ed, e10bcb446 + the manager's report
commit 7fb4abd72) against PLAN-paul-oom-140b6.md and REPORT-paul-oom-140b6.md. Scope note: the brief's base hash
015264cae is this branch's merge-base with saguaro/dev - the diff there is the whole 1.4.0-beta.6/beta.7 release
train (1338 files, each landing with its own review); the PLAN (binding) scopes this review to the three commits on
top of v1.4.0-beta.7, which is what was reviewed. 9 files, +478/-52. No code edited; no GPU, no engine run; CPU
tests only (below).

The fix does what the report says: the D-019 host reserve (max(4 GiB, 10 %) of min(MemTotal, cgroup) -
host_grow_room.hpp:26 over conversation_memory.cpp:207-227's limit) gates a K/V host-copy grow that would pin into
the OOM killer (layer.cpp:1270-1301, bool now); the refusal rides the existing refused-pin flow - relief first
(park pool, PLE, tier: generate.cpp:9193-9234), then ram_reclaim parks/drops and the fit retries, and the request
ends with the numbers only when nothing is left (generate.cpp:19744-19748 -> 19817-19819; decode waits instead,
19983-20039, D-030's pause engine the permanent breaker) - D-053/D-054 shaped. The tier's registered share is sized
beside the K/V growth (0 on Paul, "slower, logged" - the D-054 slow path) and explicit SAGUARO_PARTIAL_PIN_GIB=0
now means 0 (generate.cpp:12005-12031, expert_source.cpp:4461-4464). The report's cause-chain facts re-verified
against ref-paul-oom-140b6: 272 "gave 0.00 GiB back" lines, last grow "0.03 GiB with 3.55 GiB available (6.48
asked)" at 22:29:24, "Out of memory: Killed process" 35 s later, "registers its hottest 4.0 of 8.0 GiB", card line
612866, planner "guaranteed 1 x 1048576", the 5.99 GB / 305,560-token pre-read.

## Findings (by severity, file:line)

### MEDIUM

- M1  The load's guarantee lines now disagree. The planner still prints "the configured --max-context is guaranteed
  at load: guaranteed 1 x 1048576" (generate.cpp:8232, ref log line 75) while the new host line prints "host RAM:
  the guaranteed context is H of the configured 1048576" (generate.cpp:18016-18025) - on Paul's numbers H is
  648,249 with the fix's zero registration (host_grow_room_test's own print), so the two load lines contradict.
  beta.7 already printed the kv_ctx WARNING (generate.cpp:8176, "holds 681K or less") against the planner's
  "guaranteed", so the contradiction predates this diff; the new line is the honest one (D-001's guarantee must
  physically exist, D-019's reserve) and is warning-only per D-041. The report discloses the reconciliation as
  open ("planner change + a D-entry"): changing the planner's guarantee semantics amends a DECIDED rule, and per
  VER-5 only Ken signs a D-entry, so the coder correctly did not do it alone. Not a PLAN-required item (the plan
  never names the planner line), so not FIX-FIRST - route to the manager for Ken's sign-off list.

### LOW

- L1  The card WARNING (generate.cpp:18058-18065) now also fires when the HOST RAM is the binding bound
  (guaranteed = min(card_guaranteed, host_guaranteed), generate.cpp:18049), but its text still blames the card
  ("cannot be reached on this card even after the expert cache gives all it can"). The host block's own WARNING
  (18027-18033) carries the correct attribution, so the operator sees both - log-only, but the two lines should
  agree on the cause.
- L2  guaranteed_cells (host_grow_room.hpp:71-79) does not take SAGUARO_KV_HOST_MIB's cap, while the planner's
  guarantee does (kv_ctx_guarantee.hpp:62-63: room = min(available - headroom, pin_cap)). With a cap set under the
  RAM bound the new host line over-promises - the grow really stops at the cap (layer.cpp:1585, 1658). The line is
  new (no regression); fold it into M1's planner reconciliation.
- L3  Report nit: cause (2) says "272/342"; the ref log holds 339 "the host copy grows by" lines, 272 of them
  "gave 0.00 GiB back" - the numerator is exact, the denominator is off by 3 (the ref copy may be a subset of the
  full gate log).
- L4  relievable_ram_bytes reads complement_registered_ / complement_pin_limit_ / complement_pinned_ before taking
  complement_mu_ (expert_source.cpp:3572-3578) - the same established lock-free style as relieve_ram_floor
  (3596-3597 reads the same flags pre-lock), and its only caller (generate.cpp:18011) runs at load, single-
  threaded, so it is sound here; a runtime caller could read a stale registration state mid-unpin. Move the reads
  inside the lock if it ever gains one.

### INFO

- I1  The ungated first grow: gate=false (layer.cpp:1588 `p.backed > 0`; 1644-1646 `started`) means a state's
  FIRST grow pins the whole ask with no reserve verdict (kv_host_growth.hpp:46-48: the first grow pins the whole
  ask). In practice every elastic state is built at load and pays its start step there ("the load has its own RAM
  checks"), trims never fall below one step (kv_host_growth.hpp:55-58), and the relief ask still runs on the
  ungated grow - so the exception is load-time-shaped and in the "late" direction (D-053 untouched). A state made
  at runtime would skip the check on its first grow; noted for the record.
- I2  The pre-read skip passes an empty image vector to best_tokens (generate.cpp:16646), so for a saved
  conversation carrying images file_best can under-count and a helpful pre-read gets skipped - the cost is overlap
  only (admission still reads a file that beats the slot, generate.cpp:16636-16653). The reader thread also now
  runs best_tokens (an O(entries_) scan under SessionDir::mu_, session_dir.cpp:878-886) per request line whenever
  a slot holds a prefix - a small new cost on the reader path.
- I3  The live snapshot copies each slot's held ids (generate.cpp:22553; 4 B/token/slot, ~4 MB a slot at 1M
  context) - a modest new RAM cost beside the fix's purpose; copied only when the held state changes.
- I4  The pre-existing refused-pin flow's q==2 corners are now reachable via reserve refusal too: solo_host_fit_r
  returns false when ram_reclaim answers 2 (a read/window in flight), ending the solo request with "no RAM is left
  to back the read's context" (generate.cpp:8452-8456, 28993-28999); the admission loop breaks on q != 0 and ends
  after the vision wait (19744-19748, 19811-19819). All pre-existing (the P124e flow; this diff adds only a new
  trigger into it - before, these grows pinned into the OOM killer), audited in p3-grow-path / paul-kv-giveway
  (D-036). Recorded so the manager knows the refusal feeds it, not a new refusal path of its own.
- I5  Generated file: serve/qfn_engine.py is untouched (as is its source engines/qfn/serve/server.py) - the
  generator rule holds vacuously. No secrets, no paths outside the repo in the added lines (grep clean); the test
  comments name ref-paul-oom-140b6/server.log, an in-worktree reference.

### Checks that came back clean (the brief's list)

- Feature OFF unchanged: SAGUARO_KV_HOST_ELASTIC=0 -> host_elastic_on false (layer.cpp:768-803) -> no pool ->
  qsa_host_grow returns true at once (layer.cpp:1559), the refusal never fires; the tier block is skipped
  (generate.cpp:12007); the guarantee block stays inert (reserved == backed, generate.cpp:18010). Non-serve: both
  blocks require o.serve. Card-line VALUES are identical when host_guaranteed == max_context (only the format
  string grew). The pre-read skip fires only when a slot holds a prefix (live_best > 0), else submit_fetch as
  before. The pin_cap change alters only an explicitly set SAGUARO_PARTIAL_PIN_GIB <= 0's meaning (stated).
- Locks: no nested acquire of a non-reentrant lock - live_mu is a leaf on both sides (reader: generate.cpp:16638-16645;
  placement: 22550-22557, best_tokens/submit_fetch run outside it); relievable_ram_bytes takes only complement_mu_
  (mutable, expert_source.hpp:1282) at load; parked_block_pool_trim/held take only P.mu and release it before the
  deallocates (conversation_buffer.hpp:102-120); host_make_room runs under unlocked() (g_host_mu released,
  layer.cpp:1567-1574) and host_relief's `one` mutex is taken sequentially, never nested (generate.cpp:9204, 9231).
- Threads/stdout: live is written under live_mu by the serve thread and read under it by the stdin reader; the
  reader holds a shared_ptr (StdinShared, generate.cpp:16542-16548) so it outlives main. Every new log line is one
  fprintf(stderr) - no interleaving beyond the house's.
- CUDA multi-card / HIP / Metal: Metal - host_elastic_on needs a CUDA device, so no elastic host pool exists there;
  the refusal/guarantee are inert, the tier block is #if defined(__linux__) (generate.cpp:11995/12032); the only
  Metal-visible change is the pre-read skip (stated). HIP - layer.cpp/expert_source.cpp compile the same (the fix
  is described platform-generically; D-019 is platform-neutral). Multi-card CUDA - no per-card logic changed; the
  relief's device-sync loop is pre-existing (generate.cpp:9224-9230); the host line is process-wide, the card lines
  per-device min(card, H).
- Tests exercise the change and none weakened: the new refusal test host-compiles and runs the REAL
  host_make_room from layer.cpp on Paul's 0-give figures and pins "0 1 1" plus the refusal line
  (serve/test_server.py:1126-1149); the rewritten line test still asserts full stderr equality - its 2.50 -> 4.50
  "asked" expectation change reflects the new ask formula (D-019's reserve joins the ask, test_server.py:1106-1124),
  an equal-or-stronger assertion over the new code path.
- Arithmetic re-derived by hand and by test: reserve max(4 GiB, limit/10) = D-019; ask/judge/tier_register_cap/
  guaranteed_cells consistent (room = available + giveable + backed - reserve over per_cell = ceil(reserved/max_context),
  capped at max_context; unknown RAM passes / registers nothing); Paul: 463,400 cells pre-fix vs 648,249 with the
  fix vs the card's 612,866.

## Plan conformance

| # | Item the PLAN (and the D-entries it names as binding) requires | Status |
|---|---|---|
| 1 | The fix lands as the three named commits on v1.4.0-beta.7 (de0c8207d, d4f2180ed, e10bcb446) + the report commit | done - git log b793d8b6e..HEAD linear, four commits, tree clean |
| 2 | Correctness against D-019 (host reserve max(4 GiB, 10 %) of min(MemTotal, cgroup), no new constant) | done (de0c8207d) - host_grow_room.hpp:26; limit = min(MemTotal, cgroup, operator cap) via conversation_memory.cpp:207-227 |
| 3 | Correctness against D-053/D-054 (refusal only with every give-way exhausted; the request ends with the numbers, engine keeps running; the slow path is taken and logged) | done (d4f2180ed) - layer.cpp:1270-1301; caller flow re-walked (generate.cpp:19744-19748/19817-19819, 19983-20039, 8452-8456); the zero-registration tier is the logged slow path (generate.cpp:12028-12029) |
| 4 | The cause chain addressed (the report's six causes) | done for causes 1,2,3,5,6 (commits above); cause 4 (kv_host_unpinned/arena) is disclosed open in the report - the fix does not rely on the arena path, so the OOM cause is addressed; the message gap is an observability note for the manager |
| 5 | Check the arithmetic in host_grow_room.hpp | done (this review) - re-derived by hand and pinned by host_grow_room_test (22 checks green) |
| 6 | The new refusal path never fires while a give-way could still free room | done (this review) - relief (park pool, PLE, tier) answers before the verdict (layer.cpp:1282-1291); the refusal triggers ram_reclaim + retry; the request ends only when ram_reclaim returns 1 (nothing left); the ungated first-grow exception (I1) is in the late direction |
| 7 | Nothing on CUDA multi-card / HIP / Metal changes behaviour except as stated | done (this review) - enumerated above; the HIP/Mac build checks are the manager's (no ROCm/Mac here) |
| 8 | Generated file serve/qfn_engine.py changed only via source + generator | done - untouched, and its source engines/qfn/serve/server.py untouched |
| 9 | Tests that really exercise the change; no test flipped or weakened | done - verified above; the changed assertion is equal-or-stronger, the new test runs the real function |
| 10 | REVIEW-RESULT.md written; CPU only | done - this file; no engine, no GPU binary, no CUDA/HIP test run (the compile check built objects only) |

The report's three "Open" items (kv_host_unpinned message on arena-off configs; the pressure tick cannot give the
tier back during a prompt read - pre-existing, D-038's wait path; the planner-line disagreement, M1) are the
report's own disclosures, not PLAN items - M1's resolution needs a D-entry only Ken signs (VER-5), so they go to
the manager rather than blocking this merge.

Rules checked: CTX-1, CTX-3, CTX-7, MEM-6, ERR-8, VER-4 (via D-001/D-019/D-041/D-053/D-054 and spec.lock;
ref/SPEC-saguaro.md is not in this worktree - ref/ is excluded and the file is absent from this branch's tree and
history, so the ids come from ref-paul-oom-140b6/DECISIONS.md and spec.lock's pinned lines).

## Tests run (CPU only, one at a time; counts match the report exactly)

- host_grow_room_test - fresh g++ -std=c++20 build of engines/qfn/src/core/host_grow_room_test.cpp: 22 checks
  passed; prints "463400 cells with the old registration, 648249 with the fix (card line 612866)".
- kv_ctx_guarantee_test - fresh build: 23 OK.
- serve/test_server.py (python -m unittest, /opt/llm/saguaro/.venv/bin/python): 253 tests OK in 81 s - includes
  the new test_paul_zero_give_refuses_before_the_oom_killer and the rewritten
  test_the_line_is_the_one_the_engine_prints (both re-run alone: OK).
- serve/test_paul_kv_giveway.py: 16 OK.  serve/test_paul_kv_180k.py: 18 OK.  serve/test_paul_kv_180k_2.py: 14 OK.
- CUDA compile of the changed files (compile only, nothing run): ninja in the existing scratch/build-qfn-cuda
  (nvcc 13.1) reports "no work to do" for the three changed TUs - layer.cpp.o (23:07:50), expert_source.cpp.o
  (23:08:08), generate.cpp.o (23:15:14), each newer than its source. The report's "CUDA compile" claim holds.
- tools/review_lint.py on this file: run before committing (result recorded in the commit message).

## Left to the manager (GPU - never run here)

1. Paul gate long-ctx on the same config (P40, 31.25 GiB, Qwen4-35B-A3B pack, --resident-budget-gib 8,
   --max-context 1048576): the tier registers 0.00 of 8.0 GiB (the "nothing registered ... slower, D-054" line);
   the host-RAM guarantee line prints; the card lines print min(card, H); no "killed process" in dmesg across the
   gate; record speed vs beta.6 (the tier's GPU copies now go through the CPU - slower, logged, D-054's trade).
2. A multi-conversation growth run exercising the refusal end to end on the real box: grow refused under the
   reserve -> ram_reclaim parks an idle conversation -> the fit retries; and the exhaustion case ending a request
   with "no RAM is left to pin N cells of context in slot b" (the CPU tests fake the RAM readings).
3. HIP build/compile check of the changed files (the refusal and the tier cap apply to HIP too; no ROCm here - the
   report's compile claim was CUDA-only), and the Mac/Metal build (the changed files are platform-neutral; the
   Metal-visible change is the pre-read skip only) - hosted macOS CI (D-048) carries the Mac build.
4. M1 (and L2 with it): the planner's "guaranteed 1 x 1048576" vs the new host line - needs a D-entry proposal
   for Ken's sign-off (VER-5); the report already names it.

Review written read-only; REVIEW-RESULT.md is the only file written (force-added past the shared info/exclude, the
house way). No code edited, nothing committed but this file, no GPU touched, nothing outside the worktree.