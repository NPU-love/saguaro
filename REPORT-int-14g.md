# REPORT-int-14g - the 12-18 1.4 integration onto v1.4.0-beta.5 (= 1.4.0-beta.6)

(Written by the manager from the Opus integrator's hand-back; the harness refused its own write.)

saguaro/q1-int-14g on saguaro/q1-rel-140b5 (07758f1d19): 24 of 25 branches merged (--no-ff, one merge each), VERSION
1.4.0-beta.6 + a CHANGELOG "Fixed since beta.5" block, integration fixes 468226b4b / cec236b63 / 4987c0e59 (+ the
test_paul_kv_giveway pin fix). CPU only.

Merged: attr-changelog-history, attr-comments, attr-docs, attr-strings, check-non-linux-links, contributing-cleanup,
doc-p6-settings-guide, docs-speeds-refresh, gate-run-preflight, layer-pause-reuse-zero, mu-3-mac-pressure,
mu-4-fake-unified, mu-5-mac-facts, p11-calib-profile-reland, p3-exit-gate-kit, p3-l1-scenarios, p4-unit-7,
p7-glm-kernels-merge-1, rocm-pressure-swap, gate-parallel-scratch, p4-priority-reads-wire, mu-11-host-halves,
p3-delete-solo-session, fix-140b5-qfn-missing.

LEFT OUT: p3-delete-qe-refusals - it deletes EngineOutOfVram/EngineOutOfRam/GpuBusy (D-038, CTX-1, ERR-8) while the
base carries 1.3.11's bound (d07d9fa2c3: after ROOM_IDLE_REFUSALS_MAX idle room refusals _leave_slot raises
EngineOutOfVram/EngineOutOfRam with the numbers instead of waiting forever - the int-14a hang;
serve/test_saguaro_fake.py test_a_card_that_can_never_hold_the_prompt_ends_with_the_numbers_not_a_wait). Taking the
branch: NameError + the base test fails; dropping the bound: the hang returns. Needs Ken's decision on what 1.4 does
when the memory can never come. The GpuBusy half alone would merge.

Conflicts (all resolved keeping both intents): attr-comments vs P11's families/ move (the branch's script run, extended
to families/ in 468226b4b); attr-strings (script re-run, GLM catalogue rules retargeted to families/glm.py, the
ik2_vision_model / ik2_drafter_model code change ported by hand); gate-run-preflight (clock pins + the Mac host entry);
mu-5-mac-facts (mac_facts.hpp beside 1.3.11's ctx_check.h; 1.3.11's ArenaMem uses qualified saguaro::mem::); cec236b63
restores window.cpp's mem_pressure() that mu-3 deleted but 1.3.11's kv_short calls (Metal; not compiled on Linux);
p3-l1-scenarios (@rule tags); p4-unit-7 (decode_turn call + 1.3.11's grow-wait poll); rocm-pressure-swap (independent
additions); gate-parallel-scratch ported into check-non-linux-links' two-phase tool (one per-run folder for both
phases); p4-priority-reads-wire CHANGELOG; p3-delete-solo-session (the two solo-path tests deleted).

Integration fixes: 468226b4b rename_attr_comments.py covers families/; cec236b63 Metal mem_pressure(); 4987c0e59
gen_region_map R63 -> sched/group_policy.cpp, env_reads_allow regenerated (SAGUARO_ROPE_TABLE moved with MU-11,
p3_exit reads SAGUARO_CLOCK_CMD), p3_exit's timing_guard passes the host's clock pin; test_paul_kv_giveway's pin
updated for the beta.5 slot_fit floor argument.

Tests (CPU): top-level ctest 115/115 (base 110/110); engines/qfn ctest 141/144 (the base's pool_tasks/pool_cores + 
platform_numa_test = NUMA node 1 had 624 MB free, host state); serve 2442, 1 failure = the base's kv_giveway pin (now
fixed); tools 3717, the base's 3 failures (rename_upstream x2, repo_tidy) after 4987c0e59; CUDA sm_75 saguaro-qfn OK;
HIP syntax 91/91; check_non_linux rc 0; spec trace --check the base's 2 (MEM-14, PERF-7a lack spec.lock lines).

Card checks owed: per branch in the hand-back (attr-strings downloads, layer-pause-reuse-zero, the Mac Metal build
for mu-3/mu-5/cec236b63, mu-11 HIP + parity, p4-unit-7 builds + G0, p7-glm-kernels-merge-1, rocm-pressure-swap on
mortar, p3-delete-solo-session G1/G3 + Paul serial reads + Mac, p11 calibration, the P3 exit kit, fix-140b5-qfn-missing
via the stock update, gate-parallel-scratch two gates at once).
