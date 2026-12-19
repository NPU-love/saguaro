# REVIEW-RESULT.md - slot-alone-speed-14 local agent review

MERGE-WITH-NITS

Read-only review of `git diff e3f342fdb..HEAD` (7f3d24006 code, c11256c07 report; 2 files, +163/-2) against
PLAN-slot-alone-speed-14.md and REPORT-slot-alone-speed-14.md. Every load-bearing claim re-verified at the
source; the plan's verification re-run by me CPU-only, one at a time, GPU hidden (CUDA_VISIBLE_DEVICES/HIP_
VISIBLE_DEVICES empty for the Python suites; builds are compiles, no card touched).

## The change

One gate in the batch decode pump: `Verifier::batch_poll` now syncs the copy stream only when `copy_used_`
(engines/qfn/src/core/verify.cpp:5521-5525), matching the three sites that already gate the same sync on the
same flag - run() verify.cpp:4052-4055, the chain path verify.cpp:4011-4014, the pipelined window's done()
verify.cpp:5981-5984. A window that staged no DMA experts no longer pays an empty-stream
cudaStreamSynchronize/Query per window; one that did still waits. No switch (the plan's own requirement), one
shared decode step, the speed by condition not by a second path.

The report's central push-back - the plan's ~40 % lone-chat gap (a 1.3.3 measurement) was closed in 1.3.6
before this branch - is verified: 2909089ce "QFN: one GPU decodes through the same window pump as a layer
split" exists and deletes the serial batch window (run_slots / run_slot_rows / commit_slots /
commit_slot_prefixes / batch_launch + the paired draft launches, per its own commit message); CHANGELOG.md
carries both quoted 1.3.6 entries ("Qwen4: a chat left alone decodes at full speed ... now 97.5-100.5 %"
at CHANGELOG.md:705-707; "QFN: every conversation decodes in a batch slot, at full speed when it is alone"
at CHANGELOG.md:803). The plan's premise was stale; the coder handled it the right way - survey (item 1),
fix the one pure-overhead difference that remains (item 2), card check for the manager to settle it on
hardware (item 3).

## Correctness of the gate (checked, no bug found)

- Invariant holds: `fetch_dma` (verify.cpp:4183-4209) is the only site that enqueues on `copy_`
  (cudaMemcpyAsync :4195, copy_expert_blobs :4197, the flag-B host func :4208) and it sets `copy_used_ =
  true` (:4187) before any enqueue, with `n <= 0` (:4186) raising flag B without a copy - so "copy in
  flight" implies the flag is set, and the flag is cleared only after a successful sync (:5524). A window
  with no copy enqueued needs no sync; the old unconditional sync was pure overhead there.
- Ordering against the next window: the reset (:5524) precedes `batch_ended()` (:5534), and the next
  window's launch refuses while `b_running_` is set (batch_launch_rows :4991), released by batch_ended -
  so the next window's `fetch_dma` cannot set the flag before this window's reset is visible (b_running_
  is release/acquire, :5046/:5389). The `cudaErrorNotReady` path (:5523) returns without clearing - the
  flag persists to the next poll, as before.
- Error paths unchanged: a `qc` failure other than NotReady falls through as in the old code (the old code
  also ignored it; the sibling sites :4052/:5981 likewise do not check the copy-sync result - consistent
  idiom, pre-existing, not this diff).
- The Metal early-return (:5450-5459) is untouched and never reaches the copy stream; `copy_used_` is
  never set on that build (no fetch_dma call path).
- Computed tokens cannot move: skipping an empty-stream sync removes no wait any consumer depends on
  (flag B is raised by the host function on `copy_`, and the graph waits on it - a window that staged a
  copy still gets its sync; a window that staged none has nothing to wait for). Greedy byte-identical by
  construction, as the report claims.
- Locks/threads/stdout: the diff adds no lock (no nested-acquire question), no thread, no stdout write.

## Findings (by severity)

1. Minor (nit) - `copy_used_` is a plain `bool` (engines/qfn/include/strata/core/verify.hpp:690). Under
   `set_external_serve`, batch_serve - and with it the pool call (verify.cpp:5416) that reaches fetch_dma -
   runs on the external serving thread, while batch_poll's new read (:5521) runs on the pump thread: a
   cross-thread non-atomic access, formally a data race, and the first cross-thread read of this flag (the
   three sibling sites read it same-thread today). Practically it is ordered: the write (:4187) precedes
   the cudaLaunchHostFunc that raises flag B, the graph waits on flag B, and the pump reads only after
   cudaStreamSynchronize(cs_) returned - the graph cannot have finished before the write happened in real
   time, and the driver's API calls carry the needed barriers. A `std::atomic<bool>` (relaxed) would make
   it strictly clean. Not blocking; no functional consequence on any path I could construct.
2. Observation - no test exercises the change on CPU: verify.cpp is engine core and is not compiled by any
   CPU build (the report says so and it holds - the 86-test engines/qfn CPU ctest and the top-level suite
   never touch it; no test file references batch_poll or copy_used_). The real exercise is the CUDA sm_75
   compile gate plus the G3/mortar card checks the plan itself schedules for the manager under its "CPU
   only (no card here)" header. Expected for this file; recorded so the manager knows the gate is compile
   + card, not unit.
3. Observation (pre-existing, not this diff) - two serve-suite startup tests are load-sensitive: the
   coder's full run had 2 TimeoutExpired in serve/test_starting.py:458 and the test_load_crash twin while
   the CUDA build ran concurrently (scratch/slot14/serve.log); my clean full re-run with nothing
   concurrent passes all of them (2421 tests, OK, skipped=24). The report's isolation re-run of the two
   matches my result.

## Reviewer verification (re-run, one at a time, CPU only)

- CUDA sm_75 build (`/opt/llm/saguaro/.venv/bin/python tools/build.py scratch/build-t4`): rc 0. I forced a
  verify.cpp recompile (touch + rebuild) to see its warnings directly: the only warning is the pre-existing
  `raise_flag` unused-`f` at verify.cpp:4166 (the Metal-branch declaration unused on non-Windows; present
  at HEAD before this diff) - exactly what the report claims, no new warning. The object in the coder's
  build (scratch/build-t4/qfn/.../verify.cpp.o, 23:00) post-dates the source edit (22:33), so the F1
  change is in the compiled image. Logs: scratch/slot14/review-build-cuda*.log, build-engine.log.
- engines/qfn CPU ctest (scratch/build-cpu-qfn, -DSAGUARO_BUILD_CONVERSATION_TESTS=ON, no CUDA): 86/86
  passed, rc 0 - matches the report (scratch/slot14/review-ctest.log).
- serve suite (`python -m unittest discover -s serve`, GPU hidden): Ran 2421, OK (skipped=24), rc 0 - the
  report's "effectively 2421 OK" confirmed on a clean run (scratch/slot14/review-serve.log).
- HIP name mapping (`python tools/check_hip_compat.py`): rc 0, "every CUDA name and header the HIP build
  compiles has a mapping" - matches the report; the change uses only cudaStreamSynchronize/cudaStreamQuery,
  already mapped and used by run()/done() (scratch/slot14/review-hip-compat.log).
- HIP syntax build (tools/hip_syntax_check.py): NOT run by the coder and not runnable here - it needs
  ROCm's clang (--rocm or SAGUARO_HIP_SYNTAX_ROCM, both absent; no hipcc/clang-20 on PATH, and I cannot
  look outside the worktree). The report discloses this and lists it as owed to a ROCm box. Same category
  as the plan's own card runs under "CPU only (no card here)": hardware-gated work the plan places with
  the manager, disclosed with the exact tool named - not a coder skip of reachable work (see conformance).
- Top-level CPU ctest: skipped by the coder, disclosed with its reason (the change is confined to
  engines/qfn; verify.cpp is not compiled by any CPU build). Accepted on the decisive non-overlap argument
  - the diff touches engines/qfn/src/core/verify.cpp only, which no top-level CPU target compiles, so that
  suite cannot gate this change either way (the same argument the p3 review used for its non-overlapping
  failures).
- The plan item-1 survey: re-read in full (REPORT "Step 1" + scratch/slot14/survey.md, with the base's
  generate.cpp extracted to scratch/slot14/base_generate.cpp - the git-show comparison the plan names).
  All six axes the plan lists (draft window size, spec settings, GPU-reach wait, CPU-lane experts, graph
  capture, per-window syncs) are covered, plus three more (residual-row handoff, main-loop overhead, draft
  chain), each with file:line and expected cost. I spot-checked the cited lines against the tree - all
  match: generate.cpp:7807-7808/7873 (mtp_alone = solo_s_mtp-1), :8066-8068 (slot_drafter_rows), :7962-7966
  (solo mtp_t), :7928-7933 (MTP_DRAFT_PASSES off), :3101-3106 (LRU 24), :20657-20664 (residual copy),
  :20689-20691 (draft_launch cap + spec_min_p), :21054-21056/:21361-21366 (pump/decode_turn),
  :20354-20357 (pipe_inflight), :30543 (solo inline mtp.draft); window_plan.hpp:139 (rows
  1+min(n_sure, mtp_alone)); verify.cpp:4969-5048/5388-5446/5448-5537, :3730/:3910-3912/:3958-3960/:3998/
  :4011/:4052/:4187/:4348-4360/:4823-4838/:5981; mtp.cpp:2566-2585/2597/2750-2789/2766/2819/911/2826.
  The two "NOT fixed" axes are sound as left: 6b's event sync guards h_commitb_ against the next
  stage_batch (verify.cpp:4993-4997, correctness-bearing, confirmed in source) and axis 7's copy is
  required because slots share one arena (generate.cpp:20657-20664, confirmed).
- The report's comparison target: the deleted solo path's decode loop is the loop still in the tree for
  CLI/GEN (generate.cpp:30330-30580, ver.run/mtp.draft) - p3-delete-solo-session removed the request
  routing into the main context, not the decode loop itself, so comparing against the surviving loop is
  comparing against what the deleted path did; the survey says exactly this.

## Brief checklist

- Generated file: serve/qfn_engine.py untouched by the diff (and per the p3 record it is this tree's
  source - engines/qfn/serve/server.py and tools/saguaro/extract_qfn_engine.py do not exist here); the rule
  never engages. The diff is verify.cpp + the report, nothing else.
- Feature-OFF unchanged: the plan mandates no switch, and none was added; with DMA experts not staged the
  change removes only a no-op sync, with them staged the sync still happens - no computed byte moves.
- Tests weakened/refused: none - the diff changes no test file.
- Paths outside the repo / secrets in the diff: none (the diff is one sync gate + the report; the report
  names only in-repo paths and in-repo tools; scratch/ is not committed).
- Commits: 7f3d24006 (code) and c11256c07 (report), no Co-Authored-By / Claude-Session / Assisted-by lines
  (grepped); working tree clean after my runs (my build logs went to scratch/slot14/, the touch on
  verify.cpp changed no content).
- This review: REVIEW-RESULT.md the only file written and committed (named-path add); no code edited; no
  GPU, no engine, no nvidia-smi; no path outside the worktree read, listed or written; no sub-agents; no
  questions asked; relative paths only; no cd, no cd .., no git stash, no pkill -f/pgrep -f; scratch files
  under scratch/; no git add -A.

## Plan conformance

| # | Plan item | Status |
|---|-----------|--------|
| 1 | Survey the alone-slot batch decode vs the deleted solo path (draft window size, spec settings, GPU-reach wait, CPU-lane experts, graph capture, per-window syncs), each difference with file:line and expected cost | done (c11256c07) - REPORT "Step 1" + scratch/slot14/survey.md; all six named axes covered with file:line, spot-checked against the tree by me; the base's generate.cpp extracted (scratch/slot14/base_generate.cpp) as the plan's git-show instruction asks |
| 2 | Fix the pure scheduling/overhead differences, each in its own commit, no switch, one shared decode step | done (7f3d24006) - the survey finds exactly one such difference (per-window empty copy-stream sync, axis 6a) and F1 fixes it behind no switch; the two axes left alone are justified in source (6b correctness-bearing verify.cpp:4993-4997; axis 7 required by the shared arena generate.cpp:20657-20664), both confirmed by me |
| 3 | Write the card check for the manager: G3 (tools/gate/run.py --gate G3 --g3-baseline v1.3.10) on mangonel parallel-1 Qwen4, and mortar lone-chat decode before/after | done (c11256c07) - REPORT "Step 3" carries both checks with exact commands, hosts, bars and what to read; the plan header is "CPU only (no card here)", so writing the check is the item - running it is the manager's, as listed in the REPORT's "Card / GPU owed to the manager" |
| V | Verify: CPU ctest | done (c11256c07) - engines/qfn CPU ctest 86/86 (I re-ran: 86/86); the top-level CPU ctest was skipped with its reason disclosed - accepted: the diff touches only engines/qfn/src/core/verify.cpp, which no CPU build compiles, so no CPU suite gates it |
| V | Verify: serve suite | done (c11256c07) - 2421 tests; the coder's 2 startup timeouts were build-concurrency (disclosed, isolation re-run OK); my clean full re-run: Ran 2421, OK (skipped=24), rc 0 |
| V | Verify: CUDA sm_75 build | done (c11256c07) - 222 files rc 0; I re-ran the build (rc 0) and forced a verify.cpp recompile: only the pre-existing verify.cpp:4166 warning, no new one |
| V | Verify: HIP syntax build | not runnable in this worktree - needs ROCm's clang, absent here (the report discloses this and owes it to a ROCm box); the plan's own header ("CPU only (no card here)") places hardware-gated work with the manager, and the runnable HIP gate check_hip_compat.py was run (rc 0, re-run by me); the change uses only names already mapped and already used by run()/done() |

Every numbered plan item (1, 2, 3) is done in a commit; no numbered item is absent or pushed to later by
the coder, so no FIX-FIRST trigger. The one verification line the coder could not run (HIP syntax build)
is environment-gated exactly like the plan's own card checks, is disclosed in the REPORT with the reason
and the owed box, and has a runnable substitute gate (check_hip_compat.py, rc 0) plus the compile-gate
evidence above - recorded here for the manager, not held against the coder.

Rules checked: SCHED-2 (the plan's rule - verified: F1 keeps one shared decode step, the gate is by
condition (copy_used_) not by a second path; no solo path reintroduced); LIFE-I2 / SCHED-1 / D-001 / CTX-1
untouched (the diff is one sync gate in the batch pump - no admission, no memory-refusal change).
plans/arch-next/SPEC-saguaro.md is absent from this worktree (confirmed); the ids are as the PLAN and the
REPORT name them. tools/review_lint.py: run on this file, OK.