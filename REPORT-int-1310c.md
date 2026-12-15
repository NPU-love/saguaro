# REPORT-int-1310c - the 1.3.10-beta.3-candidate integration: thirteen branches onto int-1310b

Base: `int-1310b` (`saguaro/q1-int-1310b` at 482bf006e0, the tip this worktree started on). Branch:
`saguaro/q1-int-1310c`. Plan: ./PLAN-int-1310c.md, carried out step by step, unattended. No GPU of any
kind was used: no card test binary, no engine run, no nvidia-smi, no card load - the CUDA sources were
built (compile + link only) and the CPU-only tests were run. No sub-agents; relative paths only; no cd;
no git stash; no git add -A; scratch under scratch/ (gitignored).

**Outcome.** All thirteen named branches merged with `--no-ff` in the plan's order; `turnreuse-eos` not
merged (waits for Ken - and it is the one branch that touches `serve/qfn_engine.py`, the generated file
this tree does not hand-edit, so it stays out until its own disposition). One textual conflict (the
plan's named one in `engines/qfn/src/kernels/cuda/iq_kernels.cu`, resolved keeping both kernels'
dispatch, each behind its own switch) and two semantic conflicts the branches could not see (both
fixed, each its own commit). The build check found one latent link bug in the sm75 branch (pre-existing,
the branch never linked the engine; fixed). CUDA sm_75 build of saguaro-qfn and saguaro-ds4: rc 0.
No hipcc on this host: the HIP compile is skipped per the plan's condition. 15 CPU ctest tests and 15
Python modules/checks run one at a time - every one green (two after the fixes above). The GPU/card
tests owed to the manager are listed in §7. The tree is clean of agent working files (§4); this report
is committed and then untracked by the final commit, the house way (§8).

## 1. The merge log (the plan's order, each with its own --no-ff merge commit)

| # | branch (tip) | merge commit | what it carries | conflict |
|---|---|---|---|---|
| 1 | `saguaro/q1-mac-slot-speed` (30122d694c) | cc1fdbdef2 | the Metal slot-speed work - arena_budget/stream/window's slot bookkeeping and its arena_budget_test's cases (engines/qfn/metal only; no CPU/CUDA/HIP surface; not compiled on this Linux host) | none |
| 2 | `saguaro/q1-turn3-reuse-check` (0c80b94345) | 5e97573701 | the session-checkpoint pair review of the Mac's shared fix: the checkpoint OFF rule writes the deepest PINNED checkpoint plus the floor, the three peek readers agree on the floor, SessionDir::match tries live/deepest/floor, the slot hand-off takes the deepest strictly shallower checkpoint, and the one real edge-case bug the review found is fixed (32ca3d0b2a). File formats unchanged, 1.3.9/1.3.10 both ways | none |
| 3 | `saguaro/q1-kl-qwen4-fix` (3fd8a145d8) | df8c944d20 | tools/qfn/kl.py reaches READY and scores the planned tail on Qwen4: --batch 1 to --serve (the engine refuses a serve run without one since 1.3.7), and a per-prompt failure no longer costs the run. The frozen tools/qfn/kl-set-qwen4.json's sha256 re-verified against the report's claim (9006c31f...b9aa) | none |
| 4 | `saguaro/q1-port-sm61-expert-grp-v2` (fceb529710) | 30954934f5 | the issue-#16 reporter's v2 expert-group kernel port: the Q8_0 (T == 8) branch of the sm_61 grouped-expert DP4A kernel behind SAGUARO_SM61_EXPERT_GRP (sm61_expert_grp.cuh, the two dispatch heads' type-8 addition in iq_kernels.cu, the parity test's Q8_0 extension), the v1 tree's Q4_K/Q5_K/Q6_K branches kept with the port's transformations (64-bit shifts for __funnelshift_r per the HIP rule, the alignment check + byte-copy fallback, the cc 6.1 gate), the SETTINGS.md row and the NOTICE credit | none |
| 5 | `saguaro/q1-arch-sm61-decode` (332a50c896) | 8a3a26f941 | the sm_61 decode-once family's coverage documented (the Split-family comment in iq_kernels.cu) and the nv_defaults tables extended: the staged / decode-once expert family (SAGUARO_KQ_SPLIT, SAGUARO_EXPERT_V2K, SAGUARO_SM75_Q8ROWS1) joins the P40's table, native_mmvq's dev_class reads SAGUARO_SM75_Q8ROWS1 on sm_6x too, docs/SM61-FP16-AUDIT.md, the SETTINGS.md rows | none (iq_kernels.cu's change here is comment-only) |
| 6 | `saguaro/q1-arch-nv-gating` (37ffc3fe1f) | 31a4be9d5e | the arch/kernel gating extracted and pinned: the per-arch instruction-level (IL) kernel map moves out of native_mmvq.cu into strata/kernels/mmvq_il_table.hpp, arch_kernel_map_test.cpp pins it, docs/ARCH-NV-GATING.md and docs/MMVQ_IL_TABLE.md record the rule | none textually; step 5's native_mmvq.cu dev_class change verified intact in the merged file (see §3) |
| 7 | `saguaro/q1-arch-rdna-kernels` (708004e7c1) | 9b1eb0ec31 | the KQL decode family's HIP/RDNA arm: wave32 tuning constants (kKqlMaxWarps / the 64 KiB LDS budget) with the static_asserts pinning the compiled geometries, the HIP-build note (the compat layer's signed sudot4 keeps the family bitwise the per-entry kernels'), the NT512 run-time LDS fall-through, gemm/wmma_gemm's matching wave32 arms and their parity tests, hip_backend.cmake, the SETTINGS.md rows | none (steps 4-5's iq_kernels.cu changes verified intact: the sm61 dispatch heads at the merge, the Split comment) |
| 8 | `saguaro/q1-port-route-win` (f1071b72f1) | 4aae6cf31a | the window router ported from upstream Strata (#3476's STRATA_ROUTE_WIN) into engines/qfn as SAGUARO_ROUTE_WIN - every backend, off by default, a gfx906 build keeping its pre-port default (route_window.hpp, layer.cpp/verify.cpp/generate.cpp's wiring, its core test) - plus the hipBLASLt table check's dual-read of the MAYA_ spelling, reasoning_effort medium pinned end to end on Qwen4, the SETTINGS.md rows | none |
| 9 | `saguaro/q1-card-runner-fixes2` (c9cc0a2e84) | 02160812f8 | the card batch runner for the 1310 box - bench/card-1310/ (run_batch.py's batch driver with the three bug fixes, arms.py, ports.py, table.py, test_card1310.py, README.md). Same class as the bench/card-138 runner merged before int-1310b: the manager's card-box tools, bench/ a release directory v1.3.9 already ships | none (all new files) |
| 10 | `saguaro/q1-ds4-1214-pack` (fdb4fc5f1b) | 35a52a6955 | DeepSeek-V4.1-Flash-1214's pack side: the 1214 manifest entry (model id, 6 shards pinned by size+sha256, the Q5_K table pin, the dflash drafter file), the pack writes 1214's own chat template, tools/ds4/drafter_pack_gguf.py converting the dflash GGUF drafter to dspark.json + dspark.bin with the review's six fixes in, the stock setup command's 1214 path, the tests | none |
| 11 | `saguaro/q1-ds4-1214-dflash-map` (ab3060706a) | 6ddebb65b3 | the converter maps the real 1214 file's six top-level tensors (fc -> mtp.0.main_proj, enc.output_norm -> mtp.0.main_norm, output_norm -> mtp.<last>.norm, conf_proj -> mtp.<last>.confidence_head.proj, markov_w1/w2 -> the markov head's embed/head); an unmapped name is still refused, not guessed. A descendant of merge 10's branch (merge-base = its tip), so the merge added exactly its three commits | none |
| 12 | `saguaro/q1-int-ds4-1310` (4c1ddb5c4c) | 35fdea44f2 | the DS4.1 Flash speed ports for the DS4 card batch (the branch's own four merges): the per-architecture defaults tables mechanism, SAGUARO_DS4_ZERO_COPY_COMBINE, SAGUARO_DS4_SFX_SKIP (Basalt #2403's port), SAGUARO_DS4_PREFETCH_RECENT, the CHANGELOG/NOTICE entries and the regenerated env_switches.py | none (CHANGELOG.md auto-merged: the DS4_SFX_SKIP bullet landed after the QFN SFX_SKIP one, verified) |
| 13 | `saguaro/q1-sm75-expert-mma` (3e9e89771e) | 41ff7ccf4b | the INT8 tensor-core decode experts: sm75_mma.hpp's shared arithmetic, iq_kernels.cu's sm75_mma_kernel<TY, GU>, the SAGUARO_SM75_EXPERT_MMA gate and its three entry points, sm75_mma_test's four CPU checks, iq_multi_parity --sm75-mma's card half, the docs and the regenerated switch table | **the plan's named conflict** - resolved as §2 says |

NOT merged: `saguaro/q1-turnreuse-eos` (the plan: waits for Ken). For the record, it is the one branch
in this batch that touches `serve/qfn_engine.py` (+34/-15 per its REVIEW-RESULT) - the generated file
this tree does not hand-edit - so its merge would have engaged the extractor rule; its disposition
stays with Ken.

Fix commits after the merges (each its own commit, §2/§3): 6136958f6b (the sm75 link bug),
697248fe30 (arch_kernel_map_test's sm_61 expectation), bbeeba63dd (test_repeatable_switches's NEUTRAL).

Overall: 85 files changed, +9495/-600 (43 under engines/, 13 tools/, 8 src/, 6 bench/, 4 docs/,
3 tests/, 3 serve/ - env_switches.py generated + the two test files the branches changed; server.py and
qfn_engine.py untouched, verified by empty diff against the base - plus saguaro.py, NOTICE.md, one
include/ header, CMakeLists.txt, CHANGELOG.md). VERSION stays 1.3.10-beta.2 (the plan names no version
step; the CHANGELOG integration for this batch is the manager's, with measured numbers - §8 open
question 2).

## 2. The conflicts and how they were resolved

**The plan's named conflict (merge 13, `engines/qfn/src/kernels/cuda/iq_kernels.cu`).** Both the
sm61 expert-grp work (merge 4) and the sm75 branch insert different content at the same point - right
after `kql_down`, before `launch_gu`: ours is the `#if SAGUARO_KGEO_QWEN4 / #include
"sm61_expert_grp.cuh" / #endif`, theirs is the whole SAGUARO_SM75_EXPERT_MMA section (the gate
functions, the kernel, the launchers). Read both sides; resolved keeping both, per the plan's
instruction - the sm75 section first, then the include, then `launch_gu` (the include stays adjacent to
the dispatch that uses it, as in our tree). Verified after the resolution that both kernels' dispatch
survives, each behind its own switch:

- sm61 expert-grp: `sm61_grp_launch<TG/TD, ...>` at the heads of `launch_gu`/`launch_down` (the merged
  file's :5034/:5128), gated by SAGUARO_SM61_EXPERT_GRP inside sm61_expert_grp.cuh plus its cc 6.1 and
  shape guards; the .cuh's 42 symbols compile into the Qwen4 geo TU (nm-verified).
- sm75 mma: `sm75_mma_fits(L, s)` branch at the head of `native_expert_grouped`'s grouped path
  (:6388), gated by SAGUARO_SM75_EXPERT_MMA + SAGUARO_SM75_EXPERT_MMA_MIN, cc 7.5+ (SAGUARO_EMULATE_CC
  counts), CUDA only (the kernel and its dispatch sit in `#if !defined(__HIPCC__)`; the gate returns
  false on HIP).

The two serve different code paths (grouped vs the launch heads) and different card classes, so neither
shadows the other. The branch's other three hunks (the top-of-file `sm75_mma.hpp` include, the
`native_expert_grouped` dispatch, the KGX entry points) auto-merged and were verified present.

**The link bug the build check found (pre-existing on the sm75 branch, fixed in 6136958f6b).** The
first full build failed at the saguaro-qfn link with three undefined references:
`strata::kernels::geo_qwen4::native_expert_set_sm75_mma(int)` and its two siblings. Cause: the branch
defined those three entry points inside the file's wide anonymous namespace (`namespace {` at
iq_kernels.cu:43, closing at :5459), so both geo TUs defined them as `geo_qwen4::<anon>::...` /
`geo_flash::<anon>::...`, while `SAGUARO_KGEO_ENTRY_POINTS`' dispatching wrappers call them at
namespace scope - the same shape as `iq_set_old_kernels` over `g_old_kernels`, which sit outside. This
is NOT from the conflict resolution (the section was kept byte-identical to the branch's); the branch
compiled its two TUs but never linked the engine - its REPORT lists "the full build + link" as owed to
the manager. Fix: the three one-line definitions moved out of the anonymous namespace to where the file
keeps its other entry-point setters (beside the expdec family, before `native_expert_grouped`), the
gate functions they call staying visible from the enclosing namespace. The full build then links, rc 0.

**Semantic conflict A (fixed in 697248fe30): arch_kernel_map_test vs the merged sm_61 table.** No
textual conflict - the two branches touched different files - but nv-gating's new test (merge 6) pins
`nv_default_env(6, 1).size() == 2` ("the two measured Pascal rows", the table's state at the base),
while arch-sm61-decode (merge 5, merged earlier) extended the same table to five entries (the three
staged / decode-once expert-family rows, each measured on the 2x P40 and bitwise the per-entry kernel
it replaces, pinned by nv_defaults_test's own has() checks, which pass). The stale size check failed
the test's default scenario (the other three scenarios passed). Updated to `size() == 5` with the
message naming the composition; all four scenarios re-run OK.

**Semantic conflict B (fixed in bbeeba63dd): test_repeatable_switches's NEUTRAL baseline vs the nv-gating
move.** The same move that caused A, from the other direction: nv-gating put the IL table's four switch
reads (SAGUARO_MMVQ_IL_120 / _Q3K / _T1 / _WIDE) into `engines/qfn/include/strata/kernels/mmvq_il_table.hpp`,
and the test's scan is `engines/qfn/src` by design (its docstring: "every SAGUARO_* env switch
engines/qfn/src READS"; the 40+ include-only reads like SAGUARO_BURST_WIDE sit outside it the same
way), so the four NEUTRAL entries went stale and `test_neutral_has_nothing_stale` failed. Neither the
branch's REPORT nor its review names this test - it never ran it. Fixed per the test's own rule ("a
switch this list still names but the tree no longer reads fails ... rename or delete it here in the
same change"): the four deleted; the family's other members stay (verify.cpp still reads SAGUARO_MMVQ_IL;
arch_kernel_map_test / iq_kernels / fused_gr / mmvq_il_parity still read _ROWS, SM60_TABLE, SM61_TABLE,
SM70_TABLE, SM61_Q8IL from src), and a read moving back into src re-fails
`test_every_switch_read_is_classified` until reclassified. Re-run: 5 OK (the sm75 branch's
SAGUARO_SM75_EXPERT_MMA_MIN and the expert-grp branch's NEUTRAL entries unaffected).

Everything else merged clean (auto-merge), with the shared files verified by hand where two or more
branches touched them: `docs/SETTINGS.md` (six branches - auto-merged; test_settings_doc 5 OK over the
merged doc), `serve/env_switches.py` (four - generated; `gen_env_switch_table.py --check` rc 0),
`engines/qfn/CMakeLists.txt` (three), `native_mmvq.cu` (steps 5 and 6 - step 5's dev_class change
verified present in the merged file), `iq_kernels.cu` (steps 4, 5, 7, 13 - each side verified present
after every merge, and again at the end), `generate.cpp` (steps 2 and 8), `CHANGELOG.md` / `NOTICE.md`
(steps 12 and 4). No conflict markers anywhere in the tree (git grep clean).

## 3. The build check (the plan's: CUDA sm_75, /usr/local/cuda-13.1/bin/nvcc, a NEW build dir)

- Configure: `cmake -S . -B scratch/build-int-1310c -G Ninja -DCMAKE_BUILD_TYPE=Release
  -DMAYA_ENABLE_CUDA=ON -DCMAKE_CUDA_ARCHITECTURES=75 -DMAYA_NATIVE_EXPERTS=ON -DMAYA_BUILD_TESTS=ON
  -DCMAKE_CUDA_COMPILER=/usr/local/cuda-13.1/bin/nvcc -DCUDAToolkit_ROOT=/usr/local/cuda-13.1
  -DSAGUARO_QFN=ON` - rc 0; ggml fetched at the pinned 3cf03257f (third_party/ggml/VERSION.txt). One
  deviation, disclosed: the worktree has no `third_party/llama.cpp` (the SAGUARO_QFN_GGML_DIR default),
  so the qfn sub-build's first configure failed on the missing ggml; reconfigured with
  `-DSAGUARO_QFN_GGML_DIR=scratch/build-int-1310c/_deps/maya_llamacpp-src` - the top build's own
  FetchContent checkout, the same pinned commit (production's saguaro.py passes a real llama.cpp
  checkout the same way). Logs: scratch/configure.log, scratch/configure2.log.
- Build: `cmake --build scratch/build-int-1310c --target saguaro-qfn maya-ds4 -j 24`. First attempt
  failed at the saguaro-qfn link - the pre-existing sm75 branch bug of §2 (scratch/build.log); after
  the fix: **rc 0** (scratch/build2.log). Artifacts: `qfn/saguaro-qfn` (114 MB) +
  `qfn/libsaguaro_kq.so` + `qfn/libsaguaro_kq_tab.so`; `saguaro-ds4` (58 MB). The six CUDA TUs of
  maya-ds4 and engines/qfn's kernel TUs all went through nvcc 13.1 for sm_75.
- What this compiles that was never compiled before: the sm61 expert-grp .cuh (the T == 8 branch, its
  static_asserts, the dispatch edits - 42 symbols in the Qwen4 geo TU) and the sm75 mma kernel at its
  native sm_75 (the m8n8k16 asm sits in the compiled path, guarded `__CUDA_ARCH__ >= 750`). Caveat for
  the manager: the .cuh was compiled for an sm_75 target, NOT an sm_61 one - CUDA 13 dropped Pascal, so
  a true sm_61-target compile needs a CUDA 12.x box (owed, §7 item 1).
- Warnings: none new in any merge-touched file. The 38 iq_kernels.cu and 147 native_mmvq.cu warning
  lines are all pre-existing code (verified: none falls in a line range any branch added - the sm75
  section, the expert-grp heads, the Split comment, the wave32 constants, the nv-gating hunks are all
  clean; the two are the old kernels' #128-D "loop is not reachable" and one #20199-D pragma, repeated
  per instantiation). Logs: scratch/build.log, scratch/build2.log.
- The CPU test targets the merges added or changed, built in the same build tree (rc 0): the qfn
  sub-build's conversation_file_test, session_save_reclaim_test, session_dir_test, session_log_test,
  slot_grid_test, arch_defaults_test, nv_defaults_test, arch_kernel_map_test, route_window_test,
  tuning_header_arch_family_test, sm75_mma_test, dp4a_tile_parity; the top build's
  ds4_arch_defaults_test, ds4_sfx_skip_test, ds4_store_test.
- HIP: `which hipcc` finds nothing and this host has no ROCm, so the plan's conditional HIP compile is
  NOT done - owed to a box with ROCm (§7 item 6). `tools/check_hip_compat.py` rc 0 was run (a name
  scan, not a compile - the rdna-kernels and expert-grp branches' own disclosure stands).
- No GPU touched by any step: compile and link only; no test binary that needs a device was run.

## 4. The agent working files (the plan's clause)

Every merged branch's REPORT*/REVIEW*/FIX-REPORT* was kept out of the tree AT MERGE TIME (the
int-1310b house way: `git rm --cached` before the merge commit; the files stay on disk untracked, the
shared info/exclude names them, and each lives on in its branch's history): 19 such files on disk,
zero tracked (`git ls-files` grep: 0 matches). `bench/card-1310/` is kept as tree content - the same
class as the bench/card-138 runner int-1310b's review judged legitimate (the manager's card-box tools,
bench/ a release directory v1.3.9 already ships, CHANGELOG-ed). PLAN-int-1310c.md and ref/ stay
untracked. This report is committed (§8) and then untracked by the final commit - the plan's "remove
them in the final commit", the 1.3.10-beta.1/beta.2 pattern.

## 5. CPU tests run and their results (one at a time; the venv's python for the Python modules)

The plan names "ctest; serve/ python tests". Scope, disclosed: the ctest tests the merges added or
changed (the CPU-only ones - the full qfn sub-build ctest is 278 tests, of which ~78 are device tests
that need a card and are owed to the manager per §7; the turn3 branch's baseline classification at
482bf006e0+ stands for the rest), and the serve/ Python modules the merged serve/ changes touch plus
the tools/bench modules the merged branches' REPORTs name (the int-1310b integration pattern: every
branch REPORT's counts reproduced). Every run one at a time.

C++ (ctest, qfn sub-build scratch/build-int-1310c/qfn unless noted):

| test | from | result |
|---|---|---|
| conversation_file_test | turn3 (changed) | 1/1 Passed (5.8 s) |
| session_save_reclaim_test | turn3 (changed) | 1/1 Passed |
| session_dir_test | turn3 (changed) | 1/1 Passed (6.1 s) |
| session_log_test | turn3 (changed) | 1/1 Passed |
| slot_grid_test | turn3 (changed) | 1/1 Passed (36 checks) |
| arch_defaults_test | rdna-kernels (changed) | 1/1 Passed (OK) |
| nv_defaults_test | arch-sm61-decode (changed) | 1/1 Passed |
| arch_kernel_map_test | nv-gating (new) | 1/1 Passed - after the §2 fix A; all four scenarios OK (default, q8il, off, envrow) |
| route_window_test | route-win (new) | 1/1 Passed (ok) |
| tuning_header_arch_family_test | route-win (changed) | 1/1 Passed |
| sm75_mma_test | sm75 (new) | 1/1 Passed - OK, 16000 random blocks x 4 kinds + 1300 full rows x 4 kinds x the widths, worst \|mma - canon\| / T = 5.89e-08 (the branch REPORT's figure reproduced) |
| dp4a_tile_parity | base (the sm75 test's CPU sibling; run as the dp4a family's gate) | 1/1 Passed |
| ds4_arch_defaults_test | int-ds4 (new, top build) | 1/1 Passed (OK) |
| ds4_sfx_skip_test | int-ds4 (new, top build) | 1/1 Passed (all passed) |
| ds4_store_test | int-ds4 (changed, top build) | 1/1 Passed; re-run directly: "ds4_store_test: ALL OK", rc 0, the O_DIRECT refusal fallback exercised, the two new prefetch-recent cases execute from main (tests/ds4_store_test.cpp:1376-1377) |

Python (`/opt/llm/saguaro/.venv/bin/python`, one at a time; the system python has no jinja2):

| module | from | result |
|---|---|---|
| serve.test_legacy_env_warn | route-win / sm75 (env_switches regenerated four times) | 13 OK |
| serve.test_qwen4_frontend | route-win (changed) | 15 OK |
| serve.test_ds41_conformance | ds4-1214 (changed) | 37 OK |
| tools.test_settings_doc | expert-grp / sm61-decode / rdna / route-win / sm75 (SETTINGS.md touched by six branches) | 5 OK |
| tools.test_repeatable_switches | expert-grp / sm75 (changed); sm61-decode / rdna (ran) | 5 OK - after the §2 fix B |
| tools.test_p40_sweep_split | sm61-decode / expert-grp (changed) | 13 OK |
| tools.test_tuning_doc | expert-grp | 3 OK |
| tools.test_drafter_pack_gguf | ds4-1214 (new + extended by dflash-map) | 10 OK |
| tools.test_setup_ds4 | ds4-1214 (changed) | 115 OK |
| tools.test_ds4_drafter | ds4-1214 | 11 OK |
| bench/card-1310/test_card1310.py | card-runner-fixes2 (new) | 62 OK (the branch REPORT's 60 at its step table; the branch's later commits add two) |
| tools/check_pre75.py | sm75 / expert-grp / sm61-decode (the Pascal gate) | rc 0 - 185 CUDA sources, every sm_70+ intrinsic in a guard the sm_61 pass does not compile |
| tools/check_hip_compat.py | expert-grp / rdna / turn3 | rc 0 (a name scan, not a compile) |
| tools/gen_env_switch_table.py --check | int-ds4 / sm75 / expert-grp / route-win (env_switches.py regenerated) | rc 0 - the merged generated file is exactly what the generator produces from the merged sources |
| tools/qfn/kl.py: ast.parse + --help | kl-qwen4-fix (changed) | ast.parse OK, --help rc 0 (the branch REPORT's syntax checks) |

Every count reproduces the merged branches' own reports. No GPU, no engine, no card time in any run.

## 6. What changed (files)

85 files, +9495/-600 (§1's table by branch). The serve/ surface: `serve/env_switches.py` (generated,
four branches' switches), `serve/test_ds41_conformance.py`, `serve/test_qwen4_frontend.py` - server.py
and qfn_engine.py untouched (empty diff vs the base, verified). The generated-file rule held: no hand
edit of qfn_engine.py anywhere in this run.

## 7. The GPU / card tests owed to the manager (none run here - the cards serve other work)

Combined from the thirteen branches' REPORTs (each branch's own list, with its arms and bars, is the
authority; the headline items):

1. **expert-grp-v2** (REPORT-port-sm61-expert-grp-v2.md §5): the sm_61-target nvcc 12.x compile (CUDA
   13 dropped Pascal; this run compiled the .cuh for sm_75 only); the HIP compile or
   tools/hip_syntax_check.py with a ROCm install; `ctest -R sm61_expert_grp` on a P40 (both arms, the
   32 tolerance cases - the 14 Q8_0 ones gate the new branch); the full engine build + the existing
   expert tests with the switch off (the off path is byte-identical by construction); the P40 card load
   (UD-Q4_K_XL / UD-Q6_K / a Q8_0 quant, switch off vs on, 1-4 chats, 8K/32K reads with an EMPTY
   session folder before each load - the reporter's first read arm was contaminated by the previous
   run's session folder; the KL check vs default is the accuracy gate, greedy equality NOT expected -
   the summation reorders); the p40_sweep Qwen4 list now also sweeps SAGUARO_KQ_SPLIT /
   SAGUARO_EXPERT_V2K (bitwise - the identity gate applies).
2. **sm75-expert-mma** (REPORT-sm75-expert-mma.md §4-§5): the full build + link on the card box
   (discharged here for compile/link - the engine RUN is the manager's); `ctest -R
   iq_multi_parity_sm75_mma` on a T4 (the five pairs, the three gate refusals, "0 failures", and the
   one-shot stderr line as the proof it ran); the engine A/B grid on mangonel (4x T4: 1 / 2 / 4 chats
   with drafting, decode tok/s + host watts at the 70 W cap, the on-arm's stderr line as the witness;
   the 1-chat arm is the control - 4-row windows stay on the fallback below the default MIN 8 unless
   SAGUARO_SM75_EXPERT_MMA_MIN=4 or the load batches 2+ conversations); greedy agreement + KL over the
   frozen Qwen4 set (tools/qfn/kl-set-qwen4.json - the exact run/compare lines are the REPORT's §4);
   native_expert_bench's two-invocation timing A/B; the default suite with the switch off;
   qwen4_quant_exact on; the existing expert gates on; sm_80+; the Flash-Next (8,8) pack the gate
   accepts at 2560/640 but the harness does not check.
3. **arch-sm61-decode**: the P40 card load measuring the sm_61 table's three new rows (the table's own
   admission rule: faster or equal on the card, output within the rounding spread, Q8_0 exact).
4. **nv-gating**: its REPORT's card list (mmvq_il_parity and the IL family on the cards; the table is
   card-measured fact - docs/MMVQ_IL_TABLE.md names each one's card and PR).
5. **rdna-kernels**: the HIP on-card runs on mortar (RX 9070 XT / gfx1201, ROCm 7.1): the KQL family's
   bitwise bar against the per-entry kernels (iq_multi_parity's KQL arms on the HIP build), the WMMA
   gemm parity, check_kql's both compiled shapes (2560 x 640 and 2048 x 512), the SAGUARO_KQL default
   A/B (stays off on RDNA until the card test clears it).
6. **HIP compile of the merged tree** (the plan's conditional): no hipcc/ROCm on this host - owed to a
   box with ROCm (generate.cpp, the changed files with HIP flags; tools/hip_syntax_check.py --rocm).
7. **route-win**: the mortar load - SAGUARO_ROUTE_WIN on/off (upstream's +11 % RX 9070 XT / +8 % RX
   7900 XT numbers to reproduce or correct, labelled theirs until then); the hipBLASLt table check on
   mortar (the MAYA_ dual-read; none of the shipped gfx1201 tables loads for Qwen4 there).
8. **card-runner-fixes2**: the card batch run proving the three run_batch.py fixes (every rep a fresh
   nonced prompt, --only/--except scoping, --decode-reps/--interleave) - bench/card-1310/ on the 1310 box.
9. **ds4-1214-pack / dflash-map**: the real-file drafter conversion check (the manager's real-file
   commands are in the branch REPORT; the six mapped tensors' names and shapes are pinned by
   test_drafter_pack_gguf's REAL_TOP, the real file itself is outside the worktree); the 1214 card test.
10. **int-ds4-1310**: its §7's combined 4x T4 EP card plan - the four arms (A arch-tables smoke, B
    zero-copy, C sfx-skip, D prefetch-recent=8) plus the combined run, 1/2/4 chats decode + 32K read,
    greedy byte-compare vs baseline, with the per-arm expected results and the caveats (C is 1-chat
    only, D is placement-class, B and A are no-ops under the shipped gates).
11. **turn3-reuse-check**: its §4's classification stands - the 78 device tests ("no CUDA-capable
    device": every *_parity, the benches, cuda_device_selftest, hc_persist_*, prefill_mmq_*,
    qwen4_quant_exact, host_graph_launch_test, ...), ple_parity (the maintainer's fixture gap),
    platform_memory_test (the 8 MiB RLIMIT_MEMLOCK box limit), pool_cores_test / pool_tasks_test (this
    host's NUMA topology) - plus the session-checkpoint pair's real-engine witness.
12. **kl-qwen4-fix**: the agent-tools scoring witness (1028 on both arms, rc 0, complete meta.json) -
    a card run with the real engine.
13. Standing from 1.3.10-beta.1/beta.2 (int-1310b's REPORT): the prefault A/B, the cache-clear
    real-engine witness, the never-compiled merged generate.cpp items - unchanged by this run.

## 8. Open questions for the manager

1. **The sm75 branch was never linked before this run.** The link bug (§2) means the merged sm75 code
   is linked for the first time here; its card runs (§7 item 2) are its first real witness. The fix
   moved three one-line definitions - read-reviewed, build-verified, but the manager should know the
   branch's own "full build + link" owed item is discharged by THIS run, not by the branch.
2. **CHANGELOG / VERSION.** The plan names no version step; VERSION stays 1.3.10-beta.2 and the
   CHANGELOG's 1.3.10 section carries int-1310b's and int-ds4-1310's bullets only. The sm75 REPORT
   leaves "CHANGELOG integration's job with measured numbers" - the measurements are the card runs
   (§7), so the CHANGELOG update for this batch waits for them (the manager's call, as beta.2's did).
3. **The ctest scope.** The plan says "ctest"; this run executed the CPU-only ctest tests the merges
   added or changed (15, §5) and left the ~78 device tests to the manager (the no-GPU rule). If the
   manager wants the full CPU-side sweep re-run on this host (the turn3 branch did: 168 passed / 28
   skipped / 82 failed at its base, every failure classified as device/fixture/box-limit), it is a
   `CUDA_VISIBLE_DEVICES= ctest` away - but that runs the device-test binaries (which then fail
   without a card), which this run's constraints forbid.
4. **The sm_61-target compile.** CUDA 13.1 (this host's) dropped Pascal; the expert-grp .cuh and the
   sm_61 table's runtime paths were compiled for sm_75 here, not for an sm_61 target. A CUDA 12.x box
   owes the sm_61-target compile (§7 item 1).
5. **SAGUARO_QFN_GGML_DIR.** The worktree has no third_party/llama.cpp; the build used the top build's
   FetchContent checkout (the same pinned commit 3cf03257f). Production's saguaro.py passes a real
   llama.cpp checkout - no action owed, recorded so the configure line is reproducible.
6. **The semantic fixes (A and B) touch test expectations, not engine code.** Both were latent
   breakages on the branches themselves (neither branch ran the failing test); the fixes align the
   tests with the merged reality each branch's own report documents. If the manager prefers the
   branches' original expectations preserved, the alternative reading is that arch-sm61-decode's table
   extension or nv-gating's move should be reverted - neither is supported by their reports (both are
   the branches' deliberate, measured changes).
7. **turnreuse-eos** stays unmerged (waits for Ken); its serve/qfn_engine.py change will need the
   extractor rule's disposition when it merges (its own REVIEW-RESULT discloses the generated-file
   situation accurately).

Process: no GPU, no engine run, no nvidia-smi, no card time; GPU code built (compile + link only),
CPU-only tests run one at a time; no sub-agents; no questions asked (unattended); relative paths only,
no cd, no git stash, no git add -A; named-path commits after every step, no attribution lines;
scratch/ (the build tree, the logs, the branch files recovered from history for reading) gitignored
and uncommitted.