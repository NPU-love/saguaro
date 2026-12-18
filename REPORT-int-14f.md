# REPORT-int-14f - the 12-18 1.4 integration of the passed P4/P6/P7/P8/P11 branches

Branch saguaro/q1-int-14f (worktree /data/llm/saguaro-q1-int-14f), created from saguaro/q1-int-14e (dba2641544)
by `git worktree add -b`. Brief: logs/opencode-dev/plans/q1/int-14f/PLAN.md. CPU only; no card ran.

## 1. Merge order (first-parent, every one --no-ff)

| # | Merge | Branch | Notes |
|---|---|---|---|
| 1 | e78eb05f2c | int-p6c | docs/RELEASE-CHECKS.md conflict |
| 2 | 3067dd8c27 | int-p8a | CMakeLists.txt conflict |
| 3 | 2636f43561 | p4-split-map | task files only |
| 4 | afeec5b8ad | p4-priority-reads | CHANGELOG.md, serve/server.py |
| 5 | 9cc07125f6 | p4-crash-trace-page-all | add/add on its one test |
| 6 | 04315447e1 | p7-prep-ds4 | design doc; task files only |
| 7 | 25855bd433 | p7-prep-glm-kernels | design doc; task files only |
| 8 | fde27000f9 | p7-prep-mm3-hy4 | design doc; task files only |
| - | - | **p11-calib-profile** | **LEFT OUT** (section 3) |
| 9 | 8b2e4a5346 | p11-family-descriptors | saguaro.py, tools/test_qfn_fit.py |
| 10 | 30c7c2d70b | p11-prebuilt-packages | clean |
| 11 | 3131d5f8b7 | p11-server-split-d | serve/server.py imports |
| 12 | 44528be45e, 6a2572d852, b80950b805 | integration fixes | section 4 |
| 13 | 1030355af6 | int-14e again | its report correction only |

`git merge-base --is-ancestor` after the merges: all eleven in; p11-calib-profile out. The branch REPORT /
REVIEW-RESULT / FIX-REPORT files were dropped at each merge (their owed lists are carried in section 6).

## 2. Conflicts and how they were resolved

- **int-p6c - docs/RELEASE-CHECKS.md:** HEAD's impossible-config wording (force_config withdrawn, D-041) at
  int-p6c's renumbered steps (its inserted step makes the load run 9 and the soak 10). int-p6c's deletion of
  REPORT-int-p6b.md kept (its reviewed intent).
- **int-p8a - CMakeLists.txt:** both sides add libraries at the same spot - kept all (HEAD's saguaro_platform_lock,
  saguaro_conv_claims, maya_exec_choose/comm, comm_bench; int-p8a's saguaro_artifact, maya_sample).
- **p4-priority-reads - serve/server.py:** Service's state keeps both (P5's expert_counters, P4's prio_stats); the
  done hook books both (the per-rank expert ledger and the per-priority tally); the HTTP gate keeps HEAD's
  `_model_gate` behind the branch's `apply_model_priority(req)`; `metrics()` stays HEAD's delegation to
  serve/metrics.py, where `totals.by_priority` is ported (it would otherwise have been lost with the moved body).
  CHANGELOG: the branch's items go at the end of the 1.4 beta section.
- **p4-crash-trace-page-all - tools/test_crash_trace_page_parity.py (add/add):** HEAD's - the same module was
  already carried in and converted to behaviour tests by p1-behaviour-tests-b (0c0fabee33); the branch's other
  finding (items 21 + 22 need no code) stands.
- **p11-family-descriptors:** saguaro.py - 1.3.11's `--peer-device` args kept, comment worded to families.qfn.
  tools/test_qfn_fit.py stays deleted (the branch dissolved it), but 1.3.11's PeerTier tests (6) move to the new
  tools/test_qfn_peer_tier.py over `families.qfn` (git's rename carried 1.3.11's peer_pair / peer_holds /
  split_args_out into families/qfn.py).
- **p11-server-split-d - serve/server.py:** the import line keeps HEAD's module set (admin, auth, families,
  vision_scale and the httpserver / gpu_map / families lines) plus `driver` and `queues as srv_queue`. No body
  conflicts; a symtable check of server.py, queues.py, driver/__init__.py and metrics.py finds no unbound global.

## 3. Left out: p11-calib-profile (deep overlap, risks the beta)

The branch was built on int-14b without the P6 calibrate driver ("saguaro/q1-p6-calibrate-driver is not merged
into this base", its REPORT), so it is a second, parallel implementation of the CFG-6 machine profile:
- its tools/machine_profile.py writer/reader vs HEAD's tools/calibrate_driver/profile.py (int-p6a, via int-14d);
- tools/calibrate.py conflicts at the top: HEAD made it a thin shim over calibrate_driver/strata.py, which already
  writes var/tuning/<device-key>.toml; the branch puts its own writer into calibrate.py's run();
- the two disagree on the contract: device key `nv:1eb8` (the branch) vs `nv:10de:1eb8:sm_75` (HEAD), and
  validity by build stamp (the branch, pre-S-16) vs by tuning ABI + driver major (HEAD, S-16). Merged as is, HEAD's
  driver would write profiles the branch's load reader (serve/qfn_engine.py engine_args) never finds or rejects.
The right fix is a re-land of the branch's load half (engine_args reading the profile, its 9 serve tests) onto
calibrate_driver/profile.py's schema and validate_profile - a branch of its own, not a merge resolution.

## 4. Integration fixes (what the merges broke)

- 44528be45e - **CUDA build:** engines/qfn/src/kernels/cuda/sampler.cu - since int-p8a's p8-one-sampler,
  `SamplerParams` is `saguaro::sample::Params`, so ADL also found runtime/sample's `apply_penalties` and nvcc
  called the five calls ambiguous (int-p8a's engine side had never been compiled under the toolkit - its report
  says so). The calls are written `(apply_penalties)(...)`, keeping the kernel's own device function; no other change.
- 6a2572d852 - config/env_reads_allow.txt takes p4-priority-reads' `SAGUARO_PRIORITY_READS` (the branch predates
  the 1.4 env ban; follow-up: a settings.toml entry).
- b80950b805 - tools/gen_region_map.py (p4-split-map's tool): `--check` looks the four regions P4/P5 units already
  moved out of generate.cpp (R04 df2_vram_note, R11 chain_tail -> spec/draft_glue.cpp; R12 Turbo ->
  turbo/registry.hpp; R31 batch_groups_for -> sched/group_policy.cpp) up in their new homes and R75 anchors on
  park_tick (ram_pressure_tick is gone since p3-foreign-pressure); docs/SETTINGS.md documents
  SAGUARO_PRIORITY_READS; tools/test_migrate_live_config.py skips its four ref/ live-config tests where ref/ is
  absent (the glm_oracle rule - ref/ is local and untracked).
- REVIEW-RESULT nits: not folded - they are document-accuracy nits (the split map's overlapping Range rows, N6,
  which the map itself says to re-anchor; P7 design citations; report wording). p4-priority-reads' own review
  items F2/F3/G (the flag schedules nothing yet; "OFF = byte-identical" not strictly true for three always-on
  pieces: the model-id suffix, the by_priority metrics, the `done: ... prio=` tag) are the owner's calls, unchanged.

## 5. Test results (CPU only, CUDA_VISIBLE_DEVICES=, one suite at a time)

| Suite | int-14e | int-14f |
|---|---|---|
| CPU engine build (Ninja -j16, MAYA_BUILD_TESTS=ON + the 11 EXCLUDE targets) | OK | OK |
| ctest | 105/105 | **109/109** |
| serve (`unittest discover -s serve -t .`) | 2385, all green after its fixes | **2428 tests, OK (skipped=24)** |
| tools (`tools/run_tests.py`) | 3535: the known set | 3628 tests, 3573 ok, 44 skipped, 7F + 4E: merge-caused 4E (migrate_live_config, ref/ absent) + 3F (gen_region_map x2, settings_doc) - fixed in b80950b805, the modules re-run OK; the known set: rename_upstream x2, repo_tidy (REPORT-int-14d/14e and the other tracked records), setup_ling :310 (the documented flake, "SystemExit not raised" - fails alone here and on int-14e today too) |
| CUDA sm_75 saguaro-qfn (nvcc 13.1; llama.cpp at setup.py's LLAMA_CPP_COMMIT) | rc 0 | rc 1 (sampler.cu) -> **rc 0** after 44528be45e |
| HIP gfx1201 syntax (tools/hip_syntax_check.py, rocm-7.1-syntax) | 91/91 | **91 of 91 clean** |
| generators (`wire/gen.py --check`, `gen_tuning_table --check`, `gen_env_switch_table --check`) | OK | OK |

The full tools suite was not re-run after b80950b805 (targeted modules only). hip_syntax_check covers src/ (the
GLM/DS4/MM3/Hy4/IK2/Ling HIP sources), not engines/qfn - the QFN HIP build of int-p8a's sampler is card-host work.

## 6. Card tests owed (union of the merged branches' lists; none ran here)

1. **Builds on the hosts:** the merged tree's CUDA (sm_61 Paul, sm_75 mangonel, CUDA 12.x pre-sm_75), HIP
   (gfx1201 mortar, gfx906) and Metal (the Mac) builds - in particular int-p8a's sampler aliases
   (`strata/kernels/sampler.hpp`, `types.hpp`'s SAGUARO_SAMPLE_HD, `sampler_parity.cpp`) under HIP; the
   Windows clang-cl build (int-p6c, D-021); the `SAGUARO_QFN=ON` parent.
2. **int-p8a:** sampler_parity / verify_parity / spec_verify_parity / decode_cluster_parity on a card; QFN greedy +
   seeded output incl. DS4's sample_verify path; the artifact-source card parity, `map()`'s device path,
   large-shard timing.
3. **int-p6c (int-p6b's list rides):** the 168 GPU-block engine tests, the G1 gate, the coupled speed A/B, the
   real-model draft check, the kernel registry's launch-path wiring + on-card pick-table check per arch; the serve /
   tools GPU-locked skips re-measured on a card host; the DS4 W4A8 KL card test.
4. **p4-priority-reads:** the HIP + sm_61 + sm_75 builds with priority_reads_test; then the engine-side wiring
   (decide() in the live read loop, the per-request level on BGEN, the engine's read/wait lines tagged prio=)
   and its card run - the flag schedules nothing until then.
5. **p4-crash-trace-page-all:** the fatal trace on a real card per engine (the `saguaro: FATAL signal N - stack`
   line + addr2line); the crash page on a real failed load per engine family (load-again, last-good); Windows
   builds unaffected + NTSTATUS decode.
6. **p7-prep-ds4 / glm-kernels / mm3-hy4 (design only, owed when the ports land):** PERF-8 clean stamped baselines
   (DS4 on mangonel + mortar; GLM on mangonel + a first RDNA4 GLM baseline on mortar), G2 KL / G3 speed / G4 / GM /
   GS per unit, decode during a 32K read (DS4), the quiet-point waits, the 2xP40 ERNIE case, the Hy4 AVX1 parity
   on mangonel, the GLM graph-seam parity tests, Windows builds per engine.
7. **p11-prebuilt-packages:** packing a real stock build dir (strata-device beside the engine - see int-14e's
   one-CMake HIP note), the two CUDA packages + the Windows package installed on real machines.
8. **p11-family-descriptors / p11-server-split-d / p4-split-map:** none of their own (the QFN setup's plan check
   end to end against a real saguaro-qfn `--plan` is optional; int-p5b's list rides with split-d).
9. Plus everything in REPORT-int-14e.md section 6 (this tree contains it).
