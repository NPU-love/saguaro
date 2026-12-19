# REPORT-int-14j - the beta.10 integration onto int-14i

saguaro/q1-int-14j on int-14i (7dba61084, reviewed: rel-140b9 + the six int-14i branches). All 8 branches merged
(--no-ff, one merge commit each, in the plan's order); none left out. Every branch's task files (REPORT-<branch>,
REVIEW-RESULT, FIX-REPORT) dropped at its merge. No VERSION change (1.4.0-beta.9 stays; the manager tags beta.10).

## State found and what was kept

A scripted merge had stopped on host-guarantee-l1-l2's conflict (scratch/MERGE-STATUS.md). A local agent then
committed paul-oom-followups, host-guarantee-l1-l2 (conflict resolved), planner-metal-lines and an env-allowlist
regeneration (adb2ade92), and left mu-1-metal-ledger mid-merge: MERGE_HEAD c5028581d, 12 files staged, no markers.

- mu-1 (uncommitted): I re-ran the same merge in a throwaway worktree. Only one file conflicted,
  engines/qfn/metal/src/engine/window.cpp. The other 11 staged files matched the clean auto-merge byte for byte.
  In window.cpp the agent dropped window_vram_parts and kept MU-2's four seams. That is correct: mu-1 deletes the
  seam on purpose (the Monitor's parts come from the process Ledger now, generate.cpp metal_vram_parts), and
  nothing in the tree still calls it. My own resolution came out identical, so I kept the agent's and committed
  it (7d31a51ca).
- host-guarantee-l1-l2 (d77dedca9, the agent's): I checked generate.cpp and host_grow_room.hpp.
  - guaranteed_cells takes both paul's two-image `image` argument and the branch's `cap` argument (min(RAM, cap)).
  - The cap-binds line is there, and the L1 WARNING is split into a host-binds branch and a card-binds branch.
  - The old card text is kept verbatim in the card branch.
  Sound; kept.
- paul-oom-followups (001917b8b) and planner-metal-lines (a3cbbca8a): clean auto-merges. adb2ade92 is correct:
  check_env_ban rc 0 at HEAD.

## The merges

| # | branch (tip) | merge | conflicts and how they were resolved |
|---|--------------|-------|--------------------------------------|
| 1 | paul-oom-followups (084ee5cb1) | 001917b8b | clean |
| 2 | host-guarantee-l1-l2 (a20cfdc54) | d77dedca9 | host_grow_room_test.cpp, generate.cpp: both sides kept (checked above) |
| 3 | planner-metal-lines (afaeb738f) | a3cbbca8a | clean; + adb2ade92 env allowlist |
| 4 | mu-1-metal-ledger (c5028581d) | 7d31a51ca | window.cpp seam block: drop window_vram_parts (mu-1's intent); keep mu-2's arena_give / arena_grow / unified_used / unified_free |
| 5 | turn-save-commit-miss (05a7d4525) | 92a5ed91f | clean |
| 6 | mac-setup-friction (3ba4d5326) | 02a1ce9a0 | clean |
| 7 | nc-n0-4 (956d218b7) | 1e043309c | models/nemochonk/CMakeLists.txt, 3 hunks (below); FIX-REPORT/REVIEW-RESULT modify/delete -> dropped |
| 8 | nc-n0-5 (fc02c4ed8) | 67d6b5f23 | models/nemochonk/CMakeLists.txt, 2 hunks (below); FIX-REPORT/REVIEW-RESULT modify/delete -> dropped |

nc-n0-4. The base (N0.2's describe tool, N0.3 + N0.9's gdp/mm/hc) and n0-4 (the gdp_chunk prefill) both add to
the single nemochonk_kernels target. Resolved as the union:
- the CPU and GPU source lists and the HIP LANGUAGE list carry gdp, gdp_chunk, mm and hc;
- the base's dense_fixture_test stays next to n0-4's gdp_chunk_fixture_test;
- the python3-missing warning names every test that is not registered;
- n0-4's restored trailing newline (its N1) is kept.

nc-n0-5. This branch was cut from int-p3d before N0.3/N0.4/N0.9 landed, so its nemochonk_kernels held only DSA.
Resolved as one target holding every component:
- kernels/dsa.cpp builds on every build. dsa.cu and dsa_launch.cu build with the other .cu files when a GPU backend
  is on, and are in the HIP LANGUAGE list.
- The GPU runtime is linked PRIVATE, as n0-5 did, next to the base's maya_hip_runtime.
- maya_warnings stays PRIVATE on the library, as the base has it. n0-5 had it PUBLIC; nemochonk_dsa_test now links
  it itself, so the DSA test keeps its warnings without changing the flags on the base's tests.
- nemochonk_dsa_test is added to the fixture block, and the warning names it.
- tests/device (dsa.cu compiled as C++) and tools/hip_syntax_check.py's new models/ scan auto-merged.

## Integration fixes

- 62da47290 - models/nemochonk/kernels/gdp_chunk.cu now includes <cuda_fp16.h> on HIP too (the hip_compat copy,
  which is hip/hip_fp16.h).
  - nc-n0-5 added models/ to the HIP syntax check, which gave nc-n0-4's file its first HIP compile ever. It
    failed: "unknown type name '__half'" at :1272 and :1299, in the host workspace struct.
  - The check uses the same -include hip_compat/cuda_runtime.h as the real HIP build, so the real HIP build would
    have failed the same way.
  - mma.h stays CUDA-only. The file now passes the check.
- 683ae63b7 - tools/test_repeatable_switches.py: SAGUARO_METAL_LEAVE_SHARE is added to NEUTRAL. planner-metal-lines
  reads it in engines/qfn/src/program/generate.cpp, so it entered the src scan unclassified and failed
  test_every_switch_read_is_classified. It is a Metal memory-sizing knob like its neighbour
  SAGUARO_METAL_KEEP_FREE_GB, which --repeatable does not touch. The module re-runs 5 OK.
- CHANGELOG.md: one "Fixed/changed since beta.9" list under the 1.4.0 beta section. It covers int-14i's and
  int-14j's user-facing changes, in plain words, and every number in it comes from a branch report or a gate log.
  nemochonk N0.x and the p4-unit-9 refactor are internal and not listed.

## Checks (CPU only; no GPU use, no engine run)

- check_env_ban rc 0 (3127 reads, 2273 pairs); gen_region_map --check rc 0; gen_env_switch_table --check rc 0.
- engines/qfn ctest (standalone, SAGUARO_BUILD_TESTS + SAGUARO_BUILD_CONVERSATION_TESTS, scratch/build-qfn,
  466/466 targets): 180 tests.
  - 174 passed.
  - 4 skipped (expert_multi_test, native_hadamard_test, tq_cpu_parity, tq_cpu_parity_avx2: this host has no
    AVX-512).
  - 2 failed, the known host-NUMA pair: pool_tasks_test (Timeout) and pool_cores_test (Failed).
  This matches int-14i exactly.
- Top-level ctest (MAYA_BUILD_TESTS, scratch/build-cpu, 347/347 targets plus the 11 EXCLUDE_FROM_ALL programs
  built by name): 140/140 passed.
  - int-14i had 134. The +6 are nc-n0-4's gdp_chunk_test, gdp_chunk_gate_test and gdp_chunk_fixture_test,
    nc-n0-5's dsa_test and dsa_device_test, and mu-1's mtl_ledger_test.
  - nemochonk label: 13 tests.
- serve suite (/opt/llm/saguaro/.venv/bin/python -m unittest discover -s serve -t .): 2460 tests, skipped=24,
  1 failure: test_priority ServicePreempts.test_a_cancel_while_paused_leaves_the_line.
  - The run took 6991 s, beside two other agents' suites and my CUDA build (load ~20-30).
  - The module re-ran alone: 101 OK. No merge in int-14j touches serve code; the only serve diff since int-14i is
    paul-oom-followups' added test pins in serve/test_paul_kv_180k_2.py.
  - Conclusion: a fifo timing race under load, not merge-caused. int-14i: 2458 OK; the +2 are
    test_paul_kv_180k_2's new pins.
- tools suite (tools/run_tests.py): 3808 tests, 51 skipped. First pass: 5 failures.
  - The 3 known base failures: test_rename_upstream RealTree x2, and test_repo_tidy (the tracked REPORT-int-*
    files pre-date this merge; this report becomes one more).
  - test_repeatable_switches: caused by the merge, fixed in 683ae63b7 (module re-run 5 OK).
  - test_setup_dash IdleScreen.test_ready_and_quiet_slows_the_timers_and_lays_out_rarely (0.05 != 0.25, a timer
    read under the same load): the module re-ran alone 45 OK. No branch touches the setup dash.
  After the fix, the only standing failures are the known 3.
- CUDA sm_75 build (nvcc /usr/local/cuda-13.1, CMAKE_CUDA_ARCHITECTURES=75, -j 24, new build dirs):
  - engines/qfn target strata = saguaro-qfn (generate.cpp and every TU the merges changed) in
    scratch/build-cuda75-qfn: rc 0, linked.
  - Top-level nemochonk_kernels plus all ten nemochonk test executables in scratch/build-cuda75 (gdp_chunk.cu,
    dsa.cu and dsa_launch.cu under nvcc, and dsa_device_test linking the C++-compiled dsa.cu beside the CUDA
    library): rc 0, 0 warnings, linked. Built only, nothing run.
- HIP syntax check (tools/hip_syntax_check.py, rocm-7.1-syntax, llama.cpp-3cf03257, gfx1201, -j 16):
  - First pass: 96 of 97 clean. The one failure was gdp_chunk.cu, fixed in 62da47290.
  - The file then re-checked 1 of 1 clean, so all 97 are clean at HEAD.
- Logs: scratch/{cpu,qfn,cuda-*}-build.log, ctest-cpu2.log, ctest-qfn.log, serve-suite.log, tools-suite.log,
  hip-syntax.log.

## For the manager

- The Mac/Metal build has not been compiled here: mu-1 together with mu-2, window.cpp's merged seam block, and
  planner's probe_metal_facts. mu-1's review already owes the macOS build.
- The GPU work each branch's review owes is carried over unchanged:
  - Paul's long-context gate for paul-oom-followups and host-guarantee;
  - the GM reconcile for mu-1;
  - the nemochonk card parity runs, including a tail-chunk case for n0-4's F1;
  - a real hipcc gfx1201 build of the nemochonk kernels.
- paul-oom-followups' review M1' (the literal mid-read give was re-scoped to the clear's capped take-back) still
  needs the manager's or Ken's confirmation.
