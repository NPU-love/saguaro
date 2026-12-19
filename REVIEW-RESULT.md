VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT - p3-delete-solo-session

Reviewed `git diff e4bfb933b6ebcb28fc51a88721599975aa987e8b..HEAD` (commits a1e5c040e6 code, 18e4b1c78b report)
against PLAN-p3-delete-solo-session.md and REPORT-p3-delete-solo-session.md. Read-only review; this file is the
only write. CPU only: the two test modules the plan names were run (below); no GPU, no engine, no card.

Rules checked: LIFE-I2, SCHED-1, SCHED-2 (the plan's rules; arch-next/SPEC-saguaro.md is not in this worktree, so
the ids are taken as the PLAN and REPORT name them). The change also touches D-001 and CTX-1 (the solo path's
memory refusals), which the REPORT checks under "Rules checked".

## Verdict reasoning

No correctness bug found on a live path. Every numbered plan item is done. The plan-named tests pass. What keeps
this from a bare MERGE is a set of nits and one disclosed behaviour change (F1 below) that the manager should see
before the pre-merge card batch. The GPU speed checks the plan names are card runs the plan itself schedules for
"Card batch 2 ... before this merges into int-p3e" (the plan header: "CPU only"); the REPORT lists them under
"Card checks owed" with exact commands. They are the manager's, not this branch's.

## Findings by severity

### F1 (minor, behaviour change - disclosed; no live config exercises it): a request's `cvec=0` is now ignored
With a control vector loaded (`--control-vector-scaled`), the old engine sent every request the old way (main
context), where `want_cvec` (engines/qfn/src/program/generate.cpp:27417) honoured a request's `cvec=0`. Now every
request is a slot's, and the slot parse (adm_parse, engines/qfn/src/program/generate.cpp:22283-22326) has no `cvec`
key - the slot always reads with the loaded vector (sl.cvec = cvec_cached, e.g. generate.cpp:22853, 23230, 24335).
So a client asking for the exact answer (`experimental_speed_projection: false`, serve/qfn_engine.py:2136-2140)
gets the projected one, silently, per request. The engine says so once at start (generate.cpp:16712-16714: "the
control vector stays on for the slots' requests (a request's cvec=0 is read on a GEN 1 measurement line only)") and
the REPORT discloses it. No config under configs/ loads a control vector (grep: no `control-vector` hit), and the
key rides only an explicit client sampling flag, so this is experimental and unreachable on the live set today. The
plan's item 1 ("delete ... the non-direct admission") forces the change; it is not a required-item gap. Suggestion
for the manager: answer a `cvec=0` BGEN with the slots' refusal the way `logit_bias` is (generate.cpp:26643-26644),
or leave the start-up warning as the only signal.

### F2 (minor, dead code left, recorded): the SAGUARO_SLOT_TAKEOVER machinery is inert
The old way's admission was the only one that queued a takeover job; that caller is gone, so the machinery is dead
but kept: takeover_queue_cap (generate.cpp:17753, `[[maybe_unused]]`), takeover_save (generate.cpp:21496,
`[[maybe_unused]]`), slot_pregrow_start (generate.cpp:28727, `[[maybe_unused]]`), and takeover_tick still runs on
the loop's quiet paths (generate.cpp:26438, 26526, 31164). Nothing enqueues (no `takeover_queue.push_back` remains)
and the only BADM lines are inside takeover_land (2 in the file, both inside it - verified), so it cannot fire. The
REPORT defers it to "its own unit" (~100 lines). It is not in the plan's item-1 deletion list ("the rewrite, the
non-direct admission, solo_vram_fit and the solo request path's memory ERRs"), so this is not a required-item gap -
flagged so the manager decides whether that unit must land before the merge into int-p3e.

### F3 (nit, stale comments describing deleted machinery)
- generate.cpp:22361 - conv_place's comment still names "the old way's GEN rewrite".
- generate.cpp:26571-26572 - "BGEN <slot> <max_new> ... reads the request's prompt and first token as a GEN 1, then
  continues it in that slot" describes the deleted rewrite.
- generate.cpp:16826-16829 - the layer_pause INFO comment still says "an old-school batch admission".
- generate.cpp:19619, 21492, 21504, 21531, 23349 - comments still cite copy_to_slot (the deleted lambda).
- serve/test_line_pause.py:18-21 - the module docstring still promises "the solo path's #481 silence allowance waits
  for the BRESUME" and "the #481 watchdog still ends an engine that goes quiet WITHOUT paused"; those two tests went
  with the GEN path (the client-deadline test remains).
None changes behaviour; they read as if deleted paths still exist.

### F4 (nit, log wording under the serial setup)
adm_run's summary prints "read beside the slots" (generate.cpp:25542, and 25524 for the queued case) even when
adm_serial != nullptr - where no window runs beside the read and the decoding slots wait for it (the report's own
description). Cosmetic; the load line (generate.cpp:16744-16746) names the serial reason correctly.

### F5 (nit, vestigial parse)
serve/qfn_engine.py:1310 still sets self.slot_admit from INFO, but nothing reads it any more (the driver keys off
the BQ line, qfn_engine.py:2841). Harmless; a candidate for the same clean-up as F2.

### F6 (nit, report precision)
- The REPORT's kept-GEN list names tools/qfn/speed.py's GEN n>1 as "already refused before this branch" but not
  tools/qfn/kl.py's `--greedy N` arm (tools/qfn/kl.py:330 sends `GEN N`, refused the same pre-existing way for N>1;
  default 0, arm off). Same pre-existing breakage, untouched by this branch; worth a line in the list.
- "main_vram_fit ... backs only a GEN 1 measurement read" is true under --serve, but main_vram_fit also backs the
  SAVE/RESTORE fit (generate.cpp:26979) and the parked-conversation restore fit (generate.cpp:27971) - both dead
  under serve (SAVE/RESTORE refused with --batch, generate.cpp:26743; the parked restore is on the GEN-only main
  path). Substantively correct; noted for completeness.

### F7 (nit, style)
adm_run's picture wait tests the line with `first.find("BGENI ") != npos` (generate.cpp:25342) where the queued
test beside it uses the prefix form `first.rfind("BGENI ", 0) != 0` (generate.cpp:25483, 25516). Functionally
equivalent for a BGEN/BGENI line (a text line cannot contain "BGENI " in its keys/ids), but the prefix form is the
stricter, consistent one.

## The two engines/qfn CPU ctest failures are not this branch's

The REPORT flags pool_tasks_test (timeout) and pool_cores_test as failing and asks the review to check the base.
Both depend only on strata_kernels_cpu (engines/qfn/CMakeLists.txt:2731-2734, 3464-3466), built from
src/kernels/cpu/{expert,pool,expert_layout,q2_avx2,hadamard}.cpp (CMakeLists.txt:2527-2528). This diff touches none
of those files - its only engines/qfn changes are include/strata/program/batch_read.hpp, src/program/generate.cpp
and tests/program/batch_read_test.cpp (git diff --stat over engines/qfn/src/kernels/ and the kernels include dir is
empty). There is no build-input overlap, so these failures cannot have been introduced here; they are pre-existing /
environmental (pool timing and core-pinning tests on a shared host). A base-tree run is not possible inside this
worktree's constraints; the non-overlap is decisive.

## Checks that passed (with file:line)

- Generated file: serve/qfn_engine.py is the source in this tree - its own docstring (serve/qfn_engine.py:1-3) says
  "This file is the source: edit it directly". engines/qfn/serve/ and tools/saguaro/extract_qfn_engine.py do not
  exist here (git ls-files; the earlier REPORT-int-14d.md:164-165, REPORT-int-p3a.md:149 records confirm the
  generator rule never engages on this tree). No generated file was hand-edited outside its source.
- No paths outside the repo, no secrets in the diff (scan of added lines for /data, /tmp, /opt, /home, C:\,
  password/secret/token/key: none; the test harness's temp files go under scratch/ via tools/engine_lines.py:53-55;
  the "/tmp/pictures" argument in serve/test_lone_in_main.py is pre-existing fake-engine code, not written by the
  diff and not a filesystem path the diff creates).
- Locks (no nested acquire of a non-reentrant lock): the new serial drain (generate.cpp:23661, pipe_drain) runs
  without in_mu held; the picture_serial wait (generate.cpp:25343-25349) uses the established lock_guard(in_mu) +
  adm_lines() then pump() outside the lock; the reader-thread completion notify (generate.cpp:23993-23995) uses the
  file's existing empty-lock idiom. in_mu is std::mutex (non-reentrant) and is never taken twice on one path.
- Threads / stdout interleaving: the new warnings go to stderr (generate.cpp:16709-16711, 16712-16714, 4661-4665);
  protocol stdout lines are extended consistently (the INFO batch word now always carries " slot_admit=1
  slot_keepread=1" when batch > 0, generate.cpp:16822); the driver parses both words (serve/qfn_engine.py:1310,
  1314) and uses slot_keepread (qfn_engine.py:3048, 3057; serve/server.py:12125). The serial read waits on in_cv
  with a 2 ms poll and services BSTOP/BGEN through adm_lines (generate.cpp:23999-24010), so no line is lost.
- Feature-off behaviour: there is no feature flag - the plan deletes the old path on purpose. SAGUARO_SLOT_ADMIT=0
  is reported and ignored (generate.cpp:16709-16711); --batch 0 under --serve exits 2 (generate.cpp:7554-7558,
  pre-existing) and the server raises EngineDied before sending (serve/qfn_engine.py:3331-3332, new). No silent
  fallback to a main-context path.
- Tests really exercise the change: serve/test_lone_in_main.py EveryRequestIsABgen drives the real driver against a
  fake that speaks BGEN (generate -> BGEN 0 1; an engine with batch_slots=0 is sent nothing) and host-compiles and
  runs the engine's own refusal block (generate.cpp:26641-26648) asserting the exact ERR words; batch_read_test
  covers slot_read_serial incl. the staged-source serial case (batch_read_test.cpp:100-112). I ran both (below).
- Deleted tests covered only deleted paths: the solo GEN driver path (test_read_rate.py RestoredConversationIsNotARead
  and the solo_* cases, test_qfn_perreq_stats.py SoloReadStats, test_line_pause.py FAKE_SOLO + its two pause/#481
  tests) and the old admission's BADM classification (test_batch_admit_fallback.py test_the_engine_speaks_it). The
  GEN-path #481 allowance code they tested is gone with the path; the slot-path pause tests (7 remain) and the
  client-deadline test stay. No assertion over surviving behaviour was weakened. The fakes now speak BGEN
  (test_restart_recovery.py, test_engine_stopped.py, test_shutdown_inflight.py, test_qfn_perreq_stats.py,
  test_priority.py StopReachesTheEngine now expects BSTOP 0).
- Rewritten pins are consistent with the source (verified by grep): idle_vram_pick(cc, keep, -1,
  AdmitGive::Never) (generate.cpp:26221, 26325 - the "const int j =" form at 26325, 1 match), the vram_reclaim
  retry loop (1 match), the give inside main_vram_fit (1 match), "main_vram_fit before the measurement read" (1),
  "ERR no VRAM is left for this request's context" (0 - gone), admit_slot (0), solo_vram_fit (0),
  "elastic slots: the slot budget ... has no room for " (1), takeover_land present with both BADM printfs inside it
  (2 == 2), takeover_queue.push_back (0), adm_ram = err.rfind( (0). slot_settles/idle_vram_pick with -1 /
  AdmitGive::Never mean "no admission slot" (slot_idle.hpp:31-33, vram_park_pick.hpp:37-46); the slot being read is
  busy in every pick/park set (adm_queued via slot_waits, generate.cpp:19391-19394, 26210, 26313; slot_waits at
  22146-22148), so removing admit_slot from those sets does not expose a reading slot to a park.
- Driver wait-and-resend (#1994) intact (serve/qfn_engine.py:2804-2828, BGEN_REFUSALS_MAX at 2450); logit_bias is
  refused server-side (serve/logit_bias.py:116) and engine-side (generate.cpp:26643-26644).
- --batch >= 1 always: parallel_args (serve/qfn_engine.py:4329-4356, pre-existing, unchanged) gives --batch 1 for
  parallel absent/false/0/1/unreadable and --batch N for N; the repeatable mode passes no --batch (qfn_engine.py:4335)
  and the engine pins one slot under --serve (apply_repeatable, generate.cpp:1154-1190, runs before the batch gate
  at 7525). Setup never writes --batch (no "--batch" literal in saguaro.py); it writes "parallel" (saguaro.py:12917)
  - Mac default 2 (parallel_qwen4_mac, saguaro.py:13261-13271), 2-card RAM-tier / P40 default 2
  (families/qwen4.py:699-708). The REPORT's "Mac parallel 2, P40 2x512K parallel 2" matches the setup code.
- Kept GEN uses verified present: tools/qfn/kl.py:298 (GEN 1, logpos), tools/maya_bench.py:770/965 (gen(ids, 1),
  prompt-speed arms; routes >1-token to gen_batch on a batch engine), tools/qfn/speed.py:95 (GEN n, pre-existing
  refusal), SAVE/RESTORE refused with --batch (generate.cpp:26743).
- main_vram_fit call sites are all GEN-1 / dead-under-serve (generate.cpp:26979 RESTORE, 27373 measurement read,
  27971 parked restore, 28835 read callback, 29535 yarn rows); the solo request path's pre-request refusal is gone
  (the word now says "measurement read", generate.cpp:27360-27362, 27375).

## Tests run (the plan's, CPU only, one at a time)

- engines/qfn batch_read_test (the engine-lines host test for the admission path): ctest -R "^batch_read_test$" in
  scratch/build-qfn-cpu (rebuilt first: ninja "no work to do", so the binary matches the committed source) - 1/1
  Passed.
- serve/test_lone_in_main.py (the server test that every request is a BGEN, incl. the host-compiled engine refusal):
  CUDA_VISIBLE_DEVICES= python -m unittest serve.test_lone_in_main - 13/13 OK; EveryRequestIsABgen alone 5/5 OK
  (an engine without a slot is sent nothing; generate -> BGEN; the server always asks for a slot; the driver writes
  no GEN line; the engine refuses what its slots cannot take, host-compiled).
Not run (beyond the plan's named set, per the brief's "run ONLY the test modules the plan names"): the full serve
suite, the tools modules, the engines/qfn ctest, and every GPU/card check. The REPORT's claims about those suites
are taken as the coder's record; the pin strings they assert were verified against the source by grep (above).

## Plan conformance

| PLAN item | Status |
| --- | --- |
| 1. Direct admission the only path; delete the rewrite, the non-direct admission, solo_vram_fit and the solo path's memory ERRs; --batch >= 1 always; server sends BGEN for every request; kept GEN uses listed with why | done (a1e5c040e6). The rewrite and the ~320-line BADM admission are gone (generate.cpp:26641-26648 is now the refusal); solo_vram_fit -> main_vram_fit, GEN-1-measurement-only; the solo ERRs say "measurement read"; generate() always goes through generate_batched (serve/qfn_engine.py:3326-3333); parallel_args gives --batch 1 (serve/qfn_engine.py:4329); the REPORT's "Kept GEN uses" lists kl.py, maya_bench, speed.py and SAVE/RESTORE with reasons. |
| 2. Configs without --batch get batch = parallel; check the Mac and P40 setup configs | done (a1e5c040e6; mechanism pre-existing at the base). parallel_args (serve/qfn_engine.py:4329, called by engine_args at 4228, reached from serve/server.py:12037) turns "parallel": N into --batch N and --batch 1 when absent; the REPORT checks the Mac (parallel 2) and P40 2x512K (parallel 2) configs, which matches saguaro.py:13261-13271 and families/qwen4.py:699-708. Note: the plan points at "serve/server.py engine_args"; the conversion lives in serve/qfn_engine.py's parallel_args (serve/server.py's own engine_args at 3913 is the non-QFN path) - the behaviour the item requires is implemented and tested (serve/test_lone_in_main.py:311-322). |
| 3. Tests: the engine-lines host tests for the admission path; the server test that every request is a BGEN; run only those; REPORT with "Rules checked" (LIFE-I2, SCHED-1, SCHED-2) and the kept-GEN list | done (a1e5c040e6, 18e4b1c78b). batch_read_test (slot_read_serial) + serve/test_lone_in_main.py EveryRequestIsABgen (server side + the host-compiled engine refusal) - both run and passing here. The REPORT carries "Rules checked" (LIFE-I2, SCHED-1, SCHED-2, plus D-001/CTX-1) and the kept-GEN list. |
| 3 (speed): CB3 G3 lone chat at batch 1 vs 1.3.10 solo (SCHED-2), G1 greedy-identical | owed to the manager - a GPU card run the plan itself schedules for "Card batch 2 on int-p3d ... before this merges into int-p3e" (plan header: "CPU only"); this branch is CPU-only and the REPORT lists it under "Card checks owed" with exact commands (REPORT items 1-2). Not something the coder could run here. |

No numbered plan item is absent, and none is marked "done" by the coder while skipped: the only work left is the
card batch the plan places after this branch. The two engines/qfn ctest failures are unrelated to the diff (above).
No test over surviving behaviour was weakened; the removed tests covered only the deleted solo/BADM paths.

## For the manager

- Run the card batch (REPORT "Card checks owed" 1-5) before merging into int-p3e: the G3/G1 speed and
  greedy-identical checks, Paul's P40 serial-read load line, the Mac load-line and low-memory checks, and one kl.py
  G2 run confirming main_vram_fit still backs the GEN 1 reads.
- Decide F1 (cvec=0 on a control-vector-loaded engine: refuse the BGEN as logit_bias is, or keep the start-up
  warning) and whether F2's takeover dead-code unit must land before the merge.