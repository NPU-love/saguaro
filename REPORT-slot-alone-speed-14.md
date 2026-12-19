# REPORT-slot-alone-speed-14

Branch saguaro/q1-slot-alone-speed-14, commit 7f3d24006 on e3f342fdb (the p3-delete-solo-session tip).
CPU only, no card run. Step 1 survey, step 2 fix, step 3 card check for the manager.

## The finding: the quoted gap was closed in 1.3.6, before this branch

The plan targets the 1.3.5 finding (ref/PLAN-slot-alone-speed-1.3.5.md): on mortar (RX 9070 XT,
1.3.3 production, Qwen4 UD-Q4_K_XL HIP, --spec 3 --spec-min-p 0.7, 1M), a 100K-token conversation
alone in batch slot 0 decoded 60.7 tok/s, vs the solo path's 96.9-115.7 tok/s (70-80 % drafts
accepted) - a ~40 % gap. That measurement was on 1.3.3's SERIAL batch path.

- The serial batch window (run_slots / run_slot_rows / commit_slots / commit_slot_prefixes /
  batch_launch + the paired draft launches) was deleted by 2909089ce "QFN: one GPU decodes through
  the same window pump as a layer split" (Saguaro 1.3.6, 2026-12-11): "one pump plans, launches,
  commits and drafts every served window ... The serial batch window is gone".
- CHANGELOG 1.3.6 (CHANGELOG.md:803): "QFN: every conversation decodes in a batch slot, at full
  speed when it is alone. ... One GPU runs the same window pump as a layer split, with one group:
  the serial batch window is gone".
- CHANGELOG 1.3.6 (CHANGELOG.md:705-707): "Qwen4: a chat left alone decodes at full speed whatever
  came before it. After a neighbour ended, a chat stayed on the slower several-chats path (RX 9070
  XT: 62-65 % of its lone speed, 4 x T4: 90-94 %); now 97.5-100.5 % and 99.7-101.6 %."

So this tree (1.4 beta, a descendant of 1.3.6) already decodes a lone chat at 97.5-100.5 % of its
lone speed; the ~40 % gap is not a property of the current decode step. The step-1 survey below
confirms it at the source; the step-3 card check is what proves it on card (no card here).

## Step 1 - the current lone-slot decode step vs the deleted solo path

Compared the batch decode of a slot alone (the one window pump: generate.cpp:20904-21352,
pm_verdict 20483-20752, Verifier::batch_launch_rows verify.cpp:4969-5048, batch_serve 5388-5446,
batch_poll 5448-5537) against the solo decode loop (still in the tree for CLI/GEN,
generate.cpp:30330-30580; Verifier::run verify.cpp:3694-4090). Each axis the plan names, with
file:line and expected cost:

1. Draft window size - SAME. Both propose spec-1 MTP drafts. solo mtp_t = min(spec, kVerifyMaxT)
   generate.cpp:7962-7966, max_drafts S_mtp-1 17171-17174; batch-alone slot drafter
   slot_drafter_rows(spec, kVerifyMaxT) 8066-8068, mtp_alone = solo_s_mtp-1 = spec-1 (7807-7808,
   7873), draft_launch cap mtp_alone 20690, window rows 1+min(n_sure, mtp_alone)
   window_plan.hpp:139 (plan_slot 17678). SAGUARO_MTP_DRAFT_PASSES off by default (7928-7933).
2. Spec settings (--spec 3, --spec-min-p) - SAME alone. The draft chain is gated by o.spec_min_p:
   batch generate.cpp:20691, solo 30543 -> mtp.cpp:2766; sure_ semantics identical (mtp.cpp:2597
   draft_poll vs 2819 draft). Beside others both pass 0.0f.
3. GPU-reach wait (ver.ms_wait) - SAME metric, SAME doorbell protocol, both tight host spins.
   batch_serve ms_wait += b - last_ring() verify.cpp:5412; run() ms_wait += b - a 3998. batch_poll's
   wait loop 5494-5498 (wait = one && n_pipe==1 for a lone slot, 20914-20920); run() 3910-3912. The
   20 s watchdog stream query fires only when the last ring is >2 ms old (5500), not in normal flow.
   The 15.71 ms quoted in 1.3.5 was the serial path's, not this pump's.
4. CPU-lane experts (ver.ms_pool) - SAME per-layer pool call. batch_serve verify.cpp:5416; run()
   3958-3960. Same work for the same rows.
5. Graph capture - EQUIVALENT after warm-up. solo caches per T (capture(T) verify.cpp:3730); batch
   caches per (rows,S,hbase) LRU 24 (capture_batch 4823-4838; batch_graph_layouts
   generate.cpp:3101-3106). A fixed lone chat settles on <=3 layouts, then lookup-only.
   SAGUARO_ELASTIC_SLOTS off by default (304-307).
6. Per-window syncs - the one real difference, two parts:
    a. batch_poll synced copy_ UNCONDITIONALLY (F1 gates it at verify.cpp:5521-5525); run() (4052),
       the chain path (4011) and the pipelined window's done() (5981) all gate that sync on
       copy_used_, the flag fetch_dma sets when a window stages DMA experts (4187). A
      window that staged no DMA experts - the common case for a lone chat whose experts are
      VRAM-resident - paid an empty-stream cudaStreamSynchronize/Query per window. PURE OVERHEAD,
      fixed as F1 below.
   b. batch_launch_rows cudaEventSynchronizes the previous deferred commit (verify.cpp:4994-4997);
      the solo commit is fire-and-forget async (4348-4359). That sync guards h_commitb_ from the
      next stage_batch overwriting it while the queued commit still reads it - correctness-bearing,
      and a no-op in practice (the commit lands during the draft chain). NOT fixed.
7. Residual-row handoff - batch copies each window's rows into the slot's drafter buffer
   (generate.cpp:20657-20664, D2D + 2 event ops); the solo drafter is bound in place to the
   verifier arena (13418-13419, mtp.cpp:911, stage_source_R no-op 2826). The copy is required
   (slots share one arena) and ~us. NOT fixed.
8. Main-loop overhead - NONE in steady decode: the whole window+draft cycle is pumped inside
   decode_turn (generate.cpp:21361-21366) because pipe_inflight() (20354-20357) counts windows and
   drafts; the idle/park/turn/kv_verify ticks (26491-26494) run only when nothing is in flight.
9. Draft chain - solo runs it inline (mtp.cpp:2750-2789); batch splits it (draft_launch 20689,
   draft_poll 20788) but pumps it in a tight host loop (do-while 21054-21056) and launches the next
   gated step the moment the previous lands (mtp.cpp:2566-2585). Per-step host latency comparable.

Conclusion: the current lone-slot decode step matches the solo path on every axis the plan names.
The one pure scheduling/overhead difference is 6a; fixed as F1.

## Step 2 - F1: batch_poll gates the copy-stream sync on copy_used_

engines/qfn/src/core/verify.cpp, batch_poll: the copy_ sync is now gated on copy_used_ and reset
there (verify.cpp:5521-5525), exactly as run() (4052), the chain path (4011) and done() (5981) already do.
A window that staged no DMA experts no longer pays an empty-stream synchronize/query; a window that
did still waits for it (no host function of the window may raise flag B in the next one). Computes
the same thing - greedy byte-identical; one shared decode step, the speed by condition (copy_used_),
not by a separate path. Commit 7f3d24006, no switch.

Expected on-card impact: small, and workload-dependent. The ~40 % gap was closed in 1.3.6 (above);
F1 removes a residual per-window empty-stream sync - microseconds where no DMA expert is staged (a
VRAM-resident lone chat), a no-op where experts are offloaded and the sync was already needed. The
card check below is what measures it.

## Step 3 - card check for the manager (no card here)

1. G3 speed gate, mangonel, parallel-1 Qwen4, vs the 1.3.10 baseline:
   `tools/gate/run.py --gate G3 --host mangonel --config <parallel-1 Qwen4 cfg> --g3-baseline v1.3.10 --g3-rounds 2`
   (p3's CB3 used scratch/gate/qwen4-p1.json.) Pass = no arm slower than v1.3.10 beyond same-build
   noise (PERF-1's ~3-5 %, read as 5 %). v1.3.10 is post-1.3.6, so this is the regression gate: the
   current tree with F1 must not be slower than a build that already has the gap closed.
2. mortar lone-chat decode, before/after F1 (the 1.3.5 finding's own measurement): build e3f342fdb
   (before) and 7f3d24006 (after) for mortar (RX 9070 XT, HIP, Qwen4 UD-Q4_K_XL, --spec 3
   --spec-min-p 0.7, 1M), then on each a conversation alone in batch slot 0:
   `tools/qfn/speed.py --config <mortar parallel-1 Qwen4 cfg> --set tools/qfn/kl-set.json --out scratch/mortar-lone.json --depths 102400,307200 --decode 256 --repeat 2`
   Bar (1.3.5): a lone slot within ~5 % of the solo path at 100K and 300K (the solo reference was
   96.9-115.7 tok/s, 70-80 % drafts). Read the decode tok/s before vs after: both should sit at the
   solo reference (the gap is closed); the after-minus-before delta is F1's effect.

## Tests and builds (CPU, no card; suites one at a time)

- CUDA sm_75 saguaro-qfn (`python tools/build.py scratch/build-t4`): rc 0, 222 files, 9:27. This is
  the compile gate for the change - verify.cpp is engine core and is NOT compiled in a CPU build.
  The only verify.cpp warning in the log is the pre-existing raise_flag one (verify.cpp:4166, unused
  'f', present in HEAD, a different function); no new warning from the change.
- engines/qfn CPU ctest (standalone, -DSAGUARO_BUILD_CONVERSATION_TESTS=ON, no CUDA): 86/86 passed
  (13.84 s). The engine core (verify.cpp) needs CUDA and is not compiled here, so this is the
  CPU-kernel/spec/conversation regression, not a gate on the changed file.
- serve suite (`python -m unittest discover -s serve`): Ran 2421, errors=2, skipped=24. The 2 errors
  are subprocess.TimeoutExpired in the fake-engine startup tests (serve.test_starting.RealStart.
  test_a_failed_load..., serve.test_load_crash.RealCrash.test_a_direct_start...): they spawn a
  wrapper, SIGINT it and wait 15 s, and the concurrent CUDA build starved the shutdown wait. Both
  re-run in isolation: OK (2 tests, 3.98 s). They are startup/shutdown tests and never reach the
  decode path. Effectively 2421 OK (skipped=24), the p3 baseline.
- HIP name mapping (`python tools/check_hip_compat.py`): rc 0 - every CUDA name the HIP build
  compiles has a mapping; the change uses only cudaStreamSynchronize/cudaStreamQuery, already mapped
  (run()/done() use them).
- HIP syntax build (tools/hip_syntax_check.py): NOT run - it needs ROCm's clang (--rocm), absent
  here, and it covers src/, not engines/qfn (the changed tree). check_hip_compat.py above is the
  runnable HIP gate. Owed to a box with ROCm.
- Not run: the top-level (src/, maya engine) CPU ctest - this change is confined to engines/qfn and
  does not touch src/, so that suite is not a gate on it. (p3 ran it as a broad regression.)

## Rules checked

- SCHED-2 (the plan's rule): no separate solo path; a lone chat is batch 1 in its slot, decoded by
  the same window pump as everything else. F1 keeps one shared decode step - the gate is by
  condition (copy_used_), not by a second path. The speed claim needs the G3 + mortar card check.
- LIFE-I2 / SCHED-1 / D-001 / CTX-1: untouched - the diff is one sync gate in the batch decode pump;
  no admission, no solo path, no memory-refusal change. (Rule ids as the PLAN and the p3 REPORT name
  them; plans/arch-next/SPEC-saguaro.md is absent from this worktree.)

## Card / GPU owed to the manager

- The G3 (mangonel) and mortar lone-chat before/after card checks above.
- The HIP syntax build (tools/hip_syntax_check.py) on a box with ROCm.
- G1 greedy-identical on card if the manager wants F1's byte-identity confirmed on a real decode,
  not just by construction (the change skips an empty-stream sync; the computed tokens cannot move).

## Open questions / follow-ups

- The plan's premise (a ~40 % lone-chat gap) came from a 1.3.3 measurement; this tree closed it in
  1.3.6. If a current build still shows a lone-chat gap, it is not in the decode step surveyed here,
  and the mortar check will localise it.
- F1's expected impact is small (a residual empty-stream sync). If the mortar before/after shows no
  measurable delta, that is consistent: F1 is still correct (greedy byte-identical, removes a
  pure-overhead call three sibling sites already gate) and can stay.
- batch_launch_rows' deferred-commit event sync (verify.cpp:4994-4997) is correctness-bearing
  (guards h_commitb_) and was left alone; noted in the survey (axis 6b).