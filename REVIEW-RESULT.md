MERGE-WITH-NITS

# REVIEW-RESULT - paul-oom-followups (local agent, read-only; REVIEW-RESULT.md is the only file written)

Re-review of `git diff 395aea08cb87f09d14b567f51faa8539e14e2650..HEAD` (the branch's six commits: 1587b33c1 item 1,
94dec3394 item 2 round 1 [superseded], dd901e027 item 3, 1dd321037 the report, 5136ad38a the review-fix for round-1
M1, 23e7a3836 the report rewrite + FIX-REPORT) against PLAN-paul-oom-followups.md (its UPDATE 1 is the binding item,
mirrored in PLAN-UPDATE-1-paul-oom-followups.md), REPORT-paul-oom-followups.md and FIX-REPORT.md. 6 files,
+316/-17: engines/qfn/src/program/generate.cpp, engines/qfn/include/strata/core/host_grow_room.hpp,
engines/qfn/src/core/host_grow_room_test.cpp, serve/test_paul_kv_180k_2.py, the report, FIX-REPORT. This is the
second round: round 1 (scratch/REVIEW-RESULT-followups-worktree.md) was FIX-FIRST on one item - item 2's read-time
gate (94dec3394) was unreachable dead code. No code edited; no GPU, no engine run; CPU tests only (below).

Round-1 M1 is answered. 5136ad38a removes the dead gate (the old `!in_prompt_read && !adm_active` quiet guard is
back, allow_unpin true, the give's line unchanged) and fixes what the beta.8 trace shows really crossed the floor:
foreign_host_tick's CLEAR calling `hbroker->regrow()`, which offers the tier all of MemAvailable and re-reads the
whole trimmed set synchronously on the serve thread with no reserve, no guarantee cap and no stop. I re-verified
the mechanism against the code and the logs: the old regrow is gone (generate.cpp has no `hbroker->regrow()`; the
device path's `pbrokers[k]->regrow()` at :19166 is VRAM, a different owner), the clear now asks the tier's own
background take-back for ONE round of `host_grow::clear_take_back_bytes` (host_grow_room.hpp:124-128: at most one
SAGUARO_EXPERT_TIER_TAKE_GIB round toward the target, cut by round 2's `take_back_cap` - D-019's reserve + the K/V's
room to the guaranteed context) via `take_back_request` (the "saguaro-repin" thread, 64 MiB steps, cancelled by any
give), and park_tick's calm branch (:26085-26108) takes the rest under the same cap. The b8 trace backs the
diagnosis: the tier was 0.00 on every ledger 04:28:01-04:31:33 (ref-b8/paul-b8-longctx-server.log:2928-3036), so
the grows' "0.00 GiB back (4.64 asked)" were right; the floor was crossed inside the clear - "stall 11818 ms: park
tick" ending 04:32:09.223 (:3085) with pressure_host_enter cause=floor at 04:32:05 (:3082) and sched.resume at
04:32:09.186 (:3083), then 04:32:40 exit -> floor 04:32:48 (:3139) -> "the engine stopped unexpectedly" 04:32:56
with no sched.resume, no tick line, no first token (the serve thread was still inside restore_resident). On Paul's
numbers the cap leaves the tier nothing (5.31 + 0.88 GiB < the K/V's room to 449,955 cells + the 4 GiB reserve), so
the tier stays trimmed (file-read experts, D-054's slow path - decode was 100 % VRAM hits on Paul anyway); a roomy
96 GiB box regrows in 4 GiB rounds. host_grow_room_test drives both b8 episodes on a fake tier + fake MemAvailable
and pins that the old regrow ends under the 2.5 GiB floor while the capped one does not.

## Findings (by severity, file:line)

### MEDIUM

- M1'  Item 2's plan requirement is met by a RE-SCOPE, and the re-scope is the manager's/Ken's call, not mine to
  bless silently. The plan's item 2 asks literally: "Let the tier give during a read when the host is under the
  D-019 reserve ... make the tick consistent, with a test." That literal behaviour is NOT in the branch and cannot
  be: round 1 established (and this review re-confirms) that the tick never runs mid-read - in_prompt_read /
  adm_active are written only by the serve thread inside the read's own pump, and park_tick / foreign_host_tick run
  only on the serve thread outside those windows - so any "give during a read" gate is dead code (which is exactly
  what 94dec3394 landed and round 1 failed). The coder did not skip or defer the item: they did the deepest
  investigation of the three, found the plan's premise ("Paul's floor crossing happened mid-read", "the gate is the
  obstacle") factually wrong against the b8 logs, removed the dead code, and fixed the real cause (the clear's
  regrow) with a test - the path round 1 itself offered ("or re-scope item 2 ..."), but which round 1 framed as
  "the manager's/Ken's call". The fix is sound and the actual floor-crossing OOM is answered better than the base
  (the clear no longer re-pins into the floor and no longer stalls the serve thread), which is why this review is a
  merge verdict and not FIX-FIRST - but the re-scope of a binding plan item is surfaced here for the manager to
  confirm rather than accepted on the coder's authority. If the manager wants the literal mid-read give, that is a
  different (larger) change - wiring the give into the read pump / pressure thread - and this branch is FIX-FIRST
  against that reading.

### LOW / INFO

- L1'  The two-image guarantee VALUE is not directly unit-computed. host_grow_room_test pins per_cell_bytes /
  guaranteed_cells generically (host_grow_room_test.cpp:110-116, with ONE image) and the caller's two-image
  argument only by source string (serve/test_paul_kv_180k_2.py's `const uint64_t image = kv_host_one_conv +
  kv_host_one_conv;` pin). The report's derived values are correct by hand - the logs' set (14.16 GiB room / 43.3
  KiB a cell) gives ~343K, the test's set (434,697 with one image) gives ~326K with two - and both are <= the 438,752
  b8 reached (UPDATE 1's acceptance), but no test asserts the two-image number itself. Consistent with round 1's
  ruling that the arithmetic test + the caller pin meet the acceptance; noted so the manager knows the value is
  hand-verified, not machine-pinned.
- L2'  (carried from round 1, disclosed, not a gap) the per-cell term still under-covers the observed ~14.6-15.2
  KB/token "other" growth (UPDATE 1's own figures), inside the ~107K-cell margin between the new guarantee (~326-343K)
  and the reached context (438,752). The residual rides the margin and the D-019 reserve; the manager's card run
  reads the new "turn saves" / "PLE rows" columns as the evidence that confirms or corrects the split - "other" will
  NOT go to zero on the next run and should not be read as a regression (the report discloses this, REPORT
  lines 112-114).
- I1'  The clear's take-back guard `srcp == &src` (generate.cpp:25852) is stricter than the calm branch's
  `tier_movable = srcp != &arena_src` (:25983) - it also excludes the null-source case. More conservative/correct
  (the arena source "has no tier to give", :18840-18841, and a null source has nothing to take back); noted for the
  record, not a defect.
- I2'  The clear's round uses `clear_take_back_bytes` (min(round, toward target) + take_back_cap) rather than the
  calm branch's `gb::tier_take_back_bytes`, so it skips the calm branch's swap-bar / stall / park-free-floor
  re-checks - but it is guarded by `!fp_host_swapping` (:25852, the swap condition, as before) and the request is
  non-blocking (the re-pin runs on the background thread in cancellable 64 MiB steps), so it is strictly more
  conservative than the uncapped synchronous regrow it replaces. Not a defect.
- I3'  The ledger reads `sdir->pending_bytes()` and `ple_table.row_cache_rows() * ple_table.row_bytes()` on the
  serve thread at BDONE (generate.cpp:17618-17619). pending_bytes' mu_ is a leaf (session_dir.cpp:1343-1350; the
  bytes() accessors it sums are trivial, session_log.hpp:78-82), and the PLE read is the established lock-free
  snapshot style - the grow's relief callback already reads the same pair (generate.cpp:9215-9216). No nested
  acquire of a non-reentrant lock, no new race class (at worst a slightly stale observability figure).

### Checks that came back clean (the brief's list)

- Behaviour with the feature OFF unchanged. Item 1: the arena-on branch's kv_host_unpinned line is byte-identical
  to the old line (generate.cpp:25934-25937 concatenates to the base string); the arena-off branch (Paul's config)
  replaces a promise the pool path never kept - a log-only change, the `qsa_set_host_unpin(true)` call itself
  untouched (:25933), and host_arena_on() is a cached static (layer.cpp:1312-1319). Item 2: with no host pressure
  foreign_host_tick returns at once (`if (reqs.empty()) return;`, :25839) and the tick's quiet guard is the base's
  - the only behaviour change is at the pressure CLEAR, which is the fix. Item 3: the ledger's "other" keeps its
  clamp (`anon > named ? anon - named : 0`, :17630) and the STAT / BDONE / turn-save / grow lines are untouched;
  the guarantee's WARNING text is unchanged (only its number moves with the two-image term, :18082-18089).
- Locks / threads / stdout. No new locks. The clear's take-back runs on the serve thread but only arms the tier's
  background thread (take_back_request takes tb_mu_ as a leaf, expert_source.cpp:3918-3932; the file reads run
  outside complement_mu_, :3938-3964); resident_expert_stats takes complement_mu_ as a leaf (:4792-4798). Every new
  print is a single fprintf(stderr) - no line interleaving beyond the house's. The dead gate's removal deletes a
  read of two plain bools the serve thread owns; no new race.
- Generated file. serve/qfn_engine.py is untouched, and its source engines/qfn/serve/server.py is untouched - the
  generator rule holds vacuously. No parser consumes the changed stderr lines (the qwen4 bench tools parse the
  UNCHANGED turn-save line). No paths outside the repo and no secrets: greps over the full diff (code, report,
  FIX-REPORT) are clean; the report cites only in-repo paths (ref/, ref-b8/).
- Tests exercise the change and none weakened. Vs the base the test file only grows (the two new pins are additive;
  the item-2 pin's rewrite replaced 94dec3394's dead-code pin WITHIN the branch, and the new pin asserts strictly
  more - the absence of `hbroker->regrow()`, the presence of the capped ask, the restored guard, the absence of
  `read_live`). Every asserted string matches the current code (re-checked: `hbroker->regrow()` 0 occurrences,
  `clear_take_back_bytes(` 1, the take_back_request line 1, the restored guard 1, `read_live` 0, the item-3 pins
  present). host_grow_room_test runs the REAL clear_take_back_bytes arithmetic on the b8 episodes, not a mock.
- Commit hygiene. Six commits, author Ken Sanislo, empty trailers (no Co-Authored-By / Claude-Session /
  Assisted-by), the branch has no upstream (not pushed). "Named paths, no push" holds. The plan's "NOT here" (the
  planner's "1 x 1048576 guaranteed" disagreement, needs a D-entry from Ken) is correctly untouched.
- Round-1 nits are fixed. L1 (the report's guarantee arithmetic mixed the logs' and the test's figure sets) - the
  report now names them apart (REPORT lines 105-108: 449,955 / 450,812 on the logs, 434,697 -> ~326K on the test's
  set, the configured 1,048,576). L3 (the report's old-gate and ngram.cpp citations) - the item-2 section is
  rewritten and the ngram.cpp citation now carries the full path (REPORT line 95). ref-b8/ remains untracked (the
  manager's evidence, byte-identical to ref/ - `diff -r` clean); nothing commits it.

## Plan conformance

| # | PLAN requirement (binding) | Status |
|---|----------------------------|--------|
| 1 | kv_host_unpinned line: make the step real on the pool path if small, else print what it really does | done (1587b33c1) - the plan's permitted fallback; the "not small" reason is disclosed and verified (no bounce-staged read path exists for the pool path; layer.cpp:1405-1413, host_arena.hpp:539 is pin_paused's only reader). The arena-on line is byte-identical to the old; the arena-off line says the truth (generate.cpp:25932-25942). |
| 2 | the tier gives during a read under the D-019 reserve, with a test | done by RE-SCOPE (5136ad38a) - the literal mid-read give is unreachable (round-1 M1: the tick never runs mid-read) and was removed as dead code; the coder re-scoped item 2 to the real floor-crossing cause (the clear's hbroker->regrow) and fixed it: one capped background take-back round (clear_take_back_bytes) + the calm branch's capped rounds, tested (host_grow_room_test's b8 episodes, 52 checks). The re-scope is round-1's "manager's/Ken's call" - surfaced in M1' for confirmation, not silently accepted. |
| 3 + UPDATE 1 (binding) | (a) find the linear "other" growth; (b) remove if avoidable, else (c) count it per cell in host_grow_room's guarantee and name it as its own ledger column; acceptance: on the logs' numbers the new guarantee <= the context the host really reached, and a unit test pins the per-cell term | done (dd901e027) - (a) turn-save staging (the bulk) + the PLE row cache, reported with file:line as item 3 requires (REPORT lines 82-96), verified against ref/ (the whole/delta cadence, the ledger steps, the PLE give at run-3 log:371); (b) disclosed as not avoidable (the write-behind design holds the images until the writer lands them); (c) two ledger columns (generate.cpp:17613-17631) + the two-image per-cell term (18057-18068). Acceptance met: ~343K (logs' set) / ~326K (test's set) <= 438,752 (b8 reached); the per-cell arithmetic is pinned by host_grow_room_test and the caller's two-image argument by test_paul_kv_180k_2 (L1' notes the two-image VALUE is hand-verified, not machine-pinned). |
| - | NOT here: the planner's "1 x 1048576 guaranteed" disagreement (needs a D-entry from Ken) | correctly not addressed (the planner's line is untouched) |
| - | REPORT-paul-oom-followups.md, named paths, no attribution, no push | done (1dd321037, item 2 rewritten in 23e7a3836 + FIX-REPORT); round-1's L1 (mixed figure sets) and L3 (citations) are fixed in the rewrite; the item-2 mechanism text now matches what the code does |

The lint's rule: a required item missing or deferred makes the verdict FIX-FIRST whatever the reason. No item is
missing or deferred - item 2 is done via the re-scope path round 1 sanctioned, and the real cause is fixed and
tested - so the verdict is a merge verdict. The one judgement call this review asks the manager to make is M1':
whether the re-scope of item 2 (the plan's literal mid-read give is unreachable; the clear's capped take-back is
what landed) is accepted. That is the manager's/Ken's call per round 1, which is why it is surfaced rather than
blessed here.

Rules checked: CTX-3, MEM-7, LIFE-11 (the ids come from spec.lock's pinned lines - CTX-3 at spec.lock:41, MEM-7 at
:54, LIFE-11 at :71 - and giveback_policy_test.cpp's `@rule` tags - plus the diff's own D-019 / D-053 / D-054
references). plans/arch-next/SPEC-saguaro.md and ref/SPEC-saguaro.md are absent from this worktree and its git
history (as in both prior reviews), so the SPEC file itself could not be opened. None of the rules is altered by
the diff: the guarantee keeps CTX-3's setup-decision shape (the WARNING's text unchanged, only its number moves
with the two-image term, and it still names the lower --max-context "at setup"), the tier keeps MEM-7's order (no
new customer; the clear's take-back is capped and off the serve thread, not reordered), and D-019's reserve
arithmetic is unchanged (the cap reuses reserve_bytes / take_back_cap; host_grow_room.hpp adds one pure helper and
a comment).

## Tests run (CPU only, one at a time; counts match the report exactly)

- host_grow_room_test: fresh g++ -std=c++20 build of engines/qfn/src/core/host_grow_room_test.cpp: 52 checks
  passed, rc 0. Prints the two Paul episodes (the old clear re-pinned 5.69 / 4.81 GiB -> 0.27 / 0.50 GiB free, under
  the monitor's 2.5 GiB floor; the capped take-back holds the tier at 0.00 / 0.88 GiB -> 5.96 / 5.31 GiB free) and
  the roomy 96 GiB box (regrows to its whole 12 GiB target in 4 GiB rounds, every landed round leaving the reserve +
  the K/V's room standing).
- kv_ctx_guarantee_test: fresh build: 23 checks OK, rc 0.
- giveback_policy_test: fresh build: 38 checks passed, rc 0 (the MEM-7 / LIFE-11 give-back order; the calm branch's
  take-back the clear now defers to is unchanged by the diff).
- serve/test_paul_kv_180k_2.py (CUDA_VISIBLE_DEVICES empty, TMPDIR under scratch/): 16 tests OK - the base 14 + the
  item-2 pin (rewritten by 5136ad38a) + the item-3 pin.
- serve/test_paul_kv_giveway.py: 16 tests OK (its pins do not touch the changed lines).
- generate.cpp: g++ -std=c++20 -fsyntax-only rc 0 over the tree's fake CUDA compat headers (src/gpu/fake/compat +
  the runtime include roots, -DSTRATA_VERSION) - the changed TU is valid host-side C++. The report's nvcc 13.1
  -arch=sm_75 -c claim cannot be re-run here (no nvcc on this box); the coder's scratch/nvcc_err*.txt (#611-D
  warnings only, expert_source.hpp untouched by the diff) back it. The full CUDA link is the manager's card run.
- The coder's "engines/qfn CPU build, ctest 89/89" is their claim (scratch/build-cpu exists; generate.cpp is not in
  the CPU build - it is the engine program); the five named modules above are what the plan names and what this
  review re-ran.

## GPU left to the manager (not run here - the cards serve other work)

1. The full CUDA link of the strata target (ninja) and the HIP / Mac build check (the changes are platform-generic
   host C++ in generate.cpp plus one pure helper and a comment in host_grow_room.hpp).
2. Paul gate long-ctx, run 3's config: the ledger's new columns ("turn saves", "PLE rows") against the "other"
   residual - L2's arithmetic confirmed or corrected (expect "other" NOT to reach zero); item 2: after each
   pressure_host_exit no multi-second "stall N ms: park tick", no tier re-pin into the floor (no pressure_host_enter
   cause=floor right after a sched.resume), sched.resume printed promptly, the ledger's tier column staying where the
   cap allows (0 on Paul past the K/V's room, file-read experts); the host guarantee line's two-image term (per-cell
   ~43.3 KiB, H ~343K on the logs' numbers, the WARNING naming the lower --max-context); the kv_host_unpinned no-op
   line under pressure (arena off); no "killed process" in dmesg past 438K; decode speed vs run 3.
3. M1': the manager's / Ken's confirmation of item 2's re-scope - the plan's literal mid-read give is unreachable
   (round 1), the clear's capped background take-back is what landed, and whether that satisfies item 2 or a
   read-pump / pressure-thread give is wanted is the decision this review hands back.

Review written read-only; REVIEW-RESULT.md is the only file written and committed. No code edited, no GPU touched,
nothing outside the worktree, no test module run beyond the five named above.