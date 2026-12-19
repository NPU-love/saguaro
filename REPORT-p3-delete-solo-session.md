# REPORT-p3-delete-solo-session

Branch saguaro/q1-p3-delete-solo-session, commit a1e5c040e6 on saguaro/q1-int-14f (e4bfb933b6). CPU only, no card run.
(Written by the manager from the Opus agent's hand-back; the harness refused the agent's own write.)

Every request now runs in a batch slot; the engine's old "solo session" request path is gone.

## What the live configs ran before
SAGUARO_SLOT_ADMIT was on by default, but the engine fell back to the old way (read in the main context, then copy into
the slot) whenever concurrent_read_off() named a blocker - e.g. an expert source that stages its blobs (the GGUF in
place, an unbuffered source, SAGUARO_IO_PREFETCH).
- Paul's P40 (2x512K, --resident-budget-gib 8): the old way on every admission (its live log: "prompts are read in the
  main context and copied into their slots: an expert source that stages its blobs").
- The Mac (--mmap-experts): probably the same (not confirmed).
- mangonel x16: direct reads into the slots (91 "into their slots" lines in its live log).
- mortar: probably direct (no staged source in its config; not confirmed).
Those setups now read SERIALLY into the slot (adm_serial, named by slot_read_serial()): in-flight windows finish first,
nothing runs during the read, the decoding slots wait for it - as they waited for the old read. Card check owed on Paul.

## Deleted (engines/qfn generate.cpp, batch_read.hpp)
- The BGEN -> GEN 1 rewrite: a BGEN the slots cannot take gets "ERR BGEN: no such free slot (--batch N) or a bad
  max_new" (the rewrite's own guard's error; the server's wait-and-resend #1994 unchanged); logit_bias gets the slots'
  own refusal (the server already refuses it with --batch).
- The old admission (~320-line BADM block): copy_to_slot hand-off, SAGUARO_SLOT_TAKEOVER start, slot setup, the BADM line
  with its ram/solo refusal markers; admit_slot / admit_give / admit_max_new / adm_drain_ms / moved_in / resumed_from0 and
  every use of admit_slot (turn/keep tests, rest_candidate, slot_settles, ConvCand busy set, idle_vram_pick -> -1 /
  AdmitGive::Never, the Metal give-way, the active-source rule, SAGUARO_SLOT_CKPT_MOVE move-in/back, the YaRN note).
- copy_to_slot, solo_ring_rest, the BYIELD copy into a slot, SAGUARO_ADMIT_MERGE_FIRST (merge_at = -1).
- slot_admit (SlotAdmitSetup / slot_admit_off / slot_admit_direct -> SlotReadSetup / slot_read_serial); adm_gain and
  SAGUARO_SLOT_ADMIT_GAIN (adm_decide's prefix scan of the main context); SAGUARO_SLOT_ADMIT=0 reported and ignored.
- solo_vram_fit and the solo path's memory ERRs (D-001/CTX-1), incl. the pre-request "ERR no VRAM is left for this
  request's context"; replaced by main_vram_fit (session fit -> fresh room -> expert cache gives -> idle conversations
  parked, saved first), which backs only a GEN 1 measurement read ("this measurement read's context").
- --prefill-head-alias off under --serve (WARNING; no config sets it); adm_parse main_only = logit_bias only;
  SAGUARO_PICTURE_SERIAL (opt-in) waits in adm_run until no slot decodes. INFO: slot_admit=1 slot_keepread=1; the load
  line: "prompts are read into their slots[, the slots waiting for each read: <reason>]".

## Server / setup
serve/qfn_engine.py generate() always goes through generate_batched (BGEN/BGENI); batch_slots=0 -> EngineDied before
anything is sent; the GEN request body (~140 lines) and main_conv gone; holds_conversation looks at the slots only.
No setup change: parallel_args turns "parallel": N into --batch N (--batch 1 when absent/false/0/1/unreadable); the
repeatable mode passes no --batch (the engine pins one slot); the engine exits 2 under --serve with batch 0.
Setup-written configs: Mac parallel 2, P40 2x512K parallel 2, mortar HIP parallel 2, mangonel x16 parallel 16 (+
SAGUARO_SLOT_ADMIT=1 from families/qfn.py SPLIT_ENV, now a no-op). None sets --batch -> batch = parallel.

## Kept GEN uses
- GEN 1 in tools/qfn/kl.py (G2): needs SAGUARO_LOGPOS / SAGUARO_DUMP_FIRST_LOGITS from the main context's read_windows.
- gen(ids, 1) in tools/maya_bench.py --bench (G3's 2K/8K read arms): a prompt-speed measurement.
- GEN n>1 in tools/qfn/speed.py: already refused before this branch (already broken); untouched.
- SAVE / RESTORE: refused under --batch, dead under serve; left for the session-files work.

## Rules checked
- LIFE-I2: the only admission path reads into the request's own slot; copy-in, takeover hand-off, BADM continuation and
  BYIELD copy deleted; the fallback setups read serially into the slot.
- SCHED-1: the server sends only BGEN/BGENI; the engine refuses a BGEN it cannot place rather than running it elsewhere;
  --batch >= 1 always.
- SCHED-2: no separate solo path; a lone chat is batch 1 in its slot; serial read only where the old way also stopped
  the slots. Speed claim needs the G3 card check.
- D-001 / CTX-1: solo-path ERRs and the BADM ram/solo refusal gone; in-slot shortfalls stay slot_grow_or_end's BWAIT.

## Tests and builds (CPU, CUDA_VISIBLE_DEVICES=, one suite at a time)
- CUDA sm_75 saguaro-qfn: rc 0 (one -Waddress warning at generate.cpp:20125, already in the base).
- HIP syntax (tools/hip_syntax_check.py, gfx1201): 91/91 (covers src/, not engines/qfn).
- Top-level CPU build + 11 EXCLUDE_FROM_ALL targets + ctest: 109/109.
- engines/qfn CPU ctest: 141/143 - pool_tasks_test (timeout) and pool_cores_test FAIL (deps strata_kernels_cpu only, not
  touched; still failed alone; NOT checked on the base tree - the review must check).
- serve suite: 2421 OK (skipped=24); 7 tests covering only the deleted solo path removed.
- tools modules: test_bench 86, test_gen_region_map 26, test_grow_or_wait 8, test_repeatable_switches 5,
  test_check_env_ban 11, test_cfg7_completeness 15, test_setup_qfn 223 OK; gen_region_map --check OK; env_switches.py
  regenerated. Full tools suite not run.
- New serve/test_lone_in_main.py EveryRequestIsABgen; batch_read_test covers slot_read_serial; pins rewritten in
  test_paul_kv_rc3 / _180k_2 / _giveway / test_batch_admit_fallback; fakes speak BGEN in test_restart_recovery,
  test_engine_stopped, test_shutdown_inflight, test_qfn_perreq_stats, test_priority StopReachesTheEngine; removed:
  test_line_pause x2, read_rate solo_* + RestoredConversationIsNotARead, perreq_stats SoloReadStats.

## Card checks owed
1. CB3 G3 lone chat at batch 1 vs 1.3.10 solo (SCHED-2) on mangonel: tools/gate/run.py --gate G3 --host mangonel
   --config scratch/gate/qwen4-p1.json --g3-baseline v1.3.10 --g3-rounds 2; then the live x16 config.
2. G1 greedy-identical: mangonel p1 config; p40 with Paul's beta 2x512K config.
3. Paul's P40 serial reads: the load line "prompts are read into their slots, the slots waiting for each read: an
   expert source that stages its blobs ..."; two chats, a long read beside a decoding chat (it pauses, both answer);
   G3 on p40 vs v1.3.10.
4. The Mac: the same load-line check, then the long-conversation check at low memory.
5. G2 / kl.py: one KL run to confirm main_vram_fit still backs the GEN 1 reads.

## Follow-ups
- SAGUARO_SLOT_TAKEOVER machinery is dead code (TakeoverJob, its queue + worker, slot_pregrow, takeover_land; settings);
  takeover_save / slot_pregrow_start / takeover_queue_cap [[maybe_unused]]; ~100 lines, its own unit.
- serve/qfn_engine.py's BADM branch and PP/RDONE read handling kept for older engines and fakes.
- SAGUARO_SLOT_ADMIT still read only to say it is gone; families/qfn.py SPLIT_ENV can drop it.
- If the slot read gets a LOGPOS / first-logits dump, kl.py and the bench move to BGEN and GEN can go entirely.
