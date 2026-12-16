# REVIEW-RESULT - hip-batch-fault-226k

VERDICT: MERGE-WITH-NITS

Read-only review of `git diff 16a8a61f50458c6861e52607ec862d51a2941977..HEAD` (2 commits: `5a6ade5747` the fix,
`d15955406a` the report; 4 files, +319/-1: `engines/qfn/include/strata/core/batch_rows.hpp`,
`engines/qfn/src/core/verify.cpp`, `engines/qfn/tests/core/batch_rows_test.cpp`, `REPORT-hip-batch-fault-226k.md`)
against PLAN-hip-batch-fault-226k.md and the report. No code edited; this file is the only thing written.

## Correctness - no bug found

- **The bound math is right.** `batch_row_bound` (batch_rows.hpp:53-57): `slot_cells < 0` -> -1 (a session backed
  whole, never past - matches `first_row_past_backed`'s `backed[t] >= 0` guard, batch_rows.hpp:39);
  `session_backed < 0` -> ring fallback (defensive; `session_backed_cells` actually never returns negative -
  session.cpp:216-228 returns `min(n, s.max_cells)` with `n` >= 0); else `min`. The wiring
  (verify.cpp:4767-4770) replaces the ring-only bound, and the refusal message reports the effective bound
  (verify.cpp:4772-4773), so the named refusal is accurate.
- **Feature OFF is byte-identical.** With `SAGUARO_ELASTIC_SLOTS` off, `slot_cells` is -1 -> bound -1 ->
  `first_row_past_backed` skips, exactly as before. Feature ON and healthy: `session_slot_fit` grows the RoPE rows,
  the ring, the scores scratch, the follow pools and the host copy to the same `cells` and only then raises
  `slot_cells` (session.cpp:320-337), so `session_backed_cells >= slot_cells` and the bound equals the old one -
  no false refusal, no behaviour change (the test pins both directions, batch_rows_test.cpp:105-107). Only the
  lagging case - the fault - changes: refused by name instead of faulting the card.
- **The solo paths are untouched and were never the gap.** The two single-session window entries
  (verify.cpp:3677 `run()`, verify.cpp:5645 pipelined) are bounded by the caller's `solo_backed_cells`
  (generate.cpp:7472-7474, which already mins `session_backed_cells` across stages); the batch guard in
  `stage_batch` was the only place keyed on the ring alone, and it is the one changed.
- **Locks: no nested acquire.** The new call chain takes `g_host_mu` (layer.cpp:1420), `g_slot_mu` (layer.cpp:2153)
  and `g_rope_mu` (layer.cpp:2991) - each scoped and released inside its own layer.cpp function, sequentially.
  Those mutexes are file-static to layer.cpp; `stage_batch`'s callers (verify.cpp:4962, and the `pre_launch_`
  callback set from generate.cpp) cannot hold them. The same `session_backed_cells` is already called from the
  serve thread's solo path (generate.cpp:7473) and three more generate.cpp sites, so the locking pattern is the
  established one.
- **Threads / stdout:** no new output of any kind; the refusal's stderr line (verify.cpp:4774) is the pre-existing
  P124w one. No interleaving change.
- **Generated file:** `serve/` and `tools/` are untouched (empty diff over both) - `serve/qfn_engine.py` neither
  hand-edited nor needing regeneration.
- **No paths outside the repo, no secrets.** The diff adds no path and no credential. `ref/mortar-config.json`
  (which carries an api_key) and `ref/mortar-fault-1322.log` are evidence files excluded by the shared
  `info/exclude:39` (`ref/`) and untracked - not part of the diff, nothing leaked into it.
- **Tests are not weakened.** The diff only ADDS assertions (batch_rows_test.cpp:96-117); no existing check was
  changed from answering to refusing, none removed or loosened.

## Findings (by severity)

No FIX-FIRST and no serious findings. Nits only:

- **N1 (diagnostic inconsistency, pre-existing code):** `bwindow_note` (verify.cpp:4890-4905) still prints
  `backed <slot_cells>/<max_cells>`, and its comment (verify.cpp:4887) still describes the bound as `slot_cells`.
  On the new refusal the stderr line (verify.cpp:4774-4775) therefore shows the note's RING number beside the
  error's NARROWED bound (e.g. "backed 233472/1048576" next to "reads past the 196608 cells backed for it") -
  confusing in exactly the forensic case this fix exists for. The decision and the `err` are correct; the note
  could print the effective bound. Cosmetic, worth a follow-up line, not a merge blocker.
- **N2 (the report's `verify.cpp` syntax-check claim is not re-runnable from this worktree):** the report ran
  `g++ -fsyntax-only` against the real CUDA toolkit headers (outside the worktree); the in-tree `hip_compat`
  shim needs `hip/hip_runtime.h`, which is not in the tree, and `verify.cpp` is not in the CPU build
  (`strata_engine` is gated on CUDA/HIP, engines/qfn/CMakeLists.txt:894 - confirmed). I did not re-run it (my
  brief bars paths outside the worktree). The manager's real HIP/CUDA compile is item 2 of the GPU list below,
  so the gap is covered.
- **N3:** `batch_rows_test` pins the pure math and the 226K row set but not `stage_batch`'s one-line wiring
  (a CPU test cannot reach it, per N2); the behaviour is covered by the manager's GPU parity set. Acceptable
  for a hotfix.
- **N4 (report cites, ±1 line drift, cosmetic):** slot_sizing.hpp:72 is 71; layer.cpp:2152 is 2151;
  generate.cpp:18153 is 18152; verify.cpp:4818 (`pthw`) is 4807 (use at 4826-4828). Every other cite I checked
  is exact, including dequant_bf16.cu:394, qsa_select.cu:90/:129/:2246, vmm.cpp:320, slot_give_guard.hpp:123,
  layer.cpp:2140/:3415/:3747, layer.hpp:465/:492, session.hpp:148, session.cpp:197/:216/:273,
  generate.cpp:7472-7474/:16767/:17029/:17110-17122/:17429-17442/:20171-20181.

## Plan conformance (binding)

Every numbered PLAN item, done (commit) or missing:

1. **Step 1 - name, with file:line, every buffer a batch window reads at 226K cells and every index/size that
   can overrun (follow page tables, block-score scratch, RoPE rows, K/V backing at 233472, loaned expert slots /
   give-way race):** DONE - REPORT step 1's buffer table and candidates 1-5. I re-verified every cited line
   against HEAD (above) and the log facts against `ref/mortar-fault-1322.log`:1480-1487 (196608 cells on a
   376-slot loan, chunk 256, at 13:21:55.741; the 60,327-token read; 10 layer staging passes; 226270..226272
   backed 233472/1048576; stall 9150 ms; dequant launch; signal 11) and against `ref/mortar-config.json`
   (`--parallel 2`, `--max-context 1048576`, `--kv int8`, `--kv-resident 32768`, `SAGUARO_ELASTIC_SLOTS*=1`).
   The `slot_grow_target(226270, 4096, 1048576) = 233472` arithmetic checks (slot_sizing.hpp:71).
2. **Step 2 - the same paths on CUDA; anything HIP-only:** DONE - REPORT step 2: the overrun is host-side
   indexing arithmetic present on both; the HIP-only difference is fault severity (RDNA4 wedges the card, CUDA
   tears down the process); VMM granularity identical (vmm.cpp:320, 2 MiB chunks); wave32 shuffles correct
   (native_rope.cu:92); the ROCm-7.1 capture hazard was already closed (d077a3aa4e, cited); no gfx12 bounds row.
3. **Step 3 - CPU-side reproducer where possible (bounds asserts in a debug build of the indexing math) and a
   fix with a test:** DONE - commit `5a6ade5747`. The indexing math lives in the pure header
   (`batch_row_bound`, batch_rows.hpp:53-57) with `batch_rows_test.cpp:96-117` asserting the bounds and the
   exact 226K row set (ring alone lets 226270..226272 through; the narrowed 196608 bound refuses them; the first
   unbacked row is the one flagged). I re-ran it myself: standalone `g++ -std=c++20 -Wall -Wextra -Iengines/qfn/include`
   -> zero warnings, run -> `batch_rows_test: ok`, rc 0. (The CMake registration, CMakeLists.txt:1997-1999, is
   pre-existing.) The fix itself (verify.cpp:4767-4770) is the one-line widening; candidates 2 and 4 are covered
   by it, candidates 3 and 5 are identified-with-reasoning and left to the manager's card data (REPORT open
   questions 1-2) - the plan asks step 1 to FIND candidates and step 3 for "a fix", both satisfied; nothing
   required is deferred.
4. **Step 4 - the card repro the manager runs on mortar (own copy on :8091): exact steps and the pass check:**
   DONE - REPORT step 4: two builds (HEAD vs HEAD~1), the config's args, the two-conversation drive (a ~226K+
   decode beside a ~60K prompt read taking the loan), interleaving/repeat guidance, and a four-part pass check
   (repro without the fix; with the fix no launch failure / no signal 11 and either clean decode or the named
   refusal; a no-regression single-conversation decode past 226K; optional `SAGUARO_DEBUG_SLOT_GUARD=1` pass).
   The report maps steps 1-4 and carries a "Rules checked" section.

No required item is missing or deferred; no test went from answered to refused; no assertion weakened. Hence
not FIX-FIRST.

## Rules checked

Rules checked: none touched (engine C++ only; no SPEC file in this worktree - plans/arch-next/SPEC-saguaro.md
and tools/review_lint.py are absent; no serve/, no config, no policy change).

## Tests run in this review (CPU only, one at a time)

- `batch_rows_test` (the module this run's fix names): rebuilt standalone from the worktree and run - ok, rc 0.
  Nothing else run; no GPU binary built or run, no engine, no `nvidia-smi`.

## GPU tests left to the manager (the report's list stands, unchanged)

1. The step-4 card repro on mortar's gfx1201 (ROCm 7.1), with and without the fix - the pass check above.
2. The real HIP/ROCm-7.1 compile of `verify.cpp` and the engine, plus a CUDA compile for parity (N2).
3. The parity/regression set: `verify_parity`, `verify_batch_parity`, `kv_stream_parity`, `kv_window_parity`,
   `qsa_scores_parity` / `qsa_scores_gfx1100_parity`, `rope_parity` - the fix only widens a refusal bound.
4. A single-conversation decode past 226K on the fix build (the no-false-refusal check).

## Process

Relative paths only; no `cd ..`, no `git stash`, no `pkill -f`/`pgrep -f`; no sub-agents; no questions asked.
Scratch under `scratch/review-hip-batch-226k/` (the rebuilt test binary). One disclosed deviation of my own: an
early `ls` of a toolchain include directory outside the worktree while checking whether N2's syntax check was
re-runnable - nothing was read from it beyond the listing, and the check was not run. REVIEW-RESULT.md is the
only file written and the only thing committed (force-added past the shared `info/exclude:42`, the house way);
no code edited; no attribution lines.