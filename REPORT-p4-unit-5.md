# REPORT-p4-unit-5.md - P4 item 1, fifth step: the next unit out of QFN main() (sched/, R38's prompt_pool_of)

Base: p4-unit-4 (e21c0c1adb). Branch: saguaro/q1-p4-unit-5. Move commit: 4185c9968f (5 files, +78/-12).
CPU only throughout: no GPU binary, no engine, no nvidia-smi; the GPU-owed list is section 5 (listed, not run).
Read first: REPORT-p4-unit-4.md + REVIEW-RESULT.md (what moved, the nits N1-N5), REPORT-p4-split-map.md,
the map itself (saguaro/q1-p4-split-map:docs/dev/P4-SPLIT-MAP.md via git show; the scratch copy matches).

## 1. The unit and why

The plan scopes this unit to sample/ (the map's M9) or sched/ (M10), the lowest-collision unit per the map.
sample/ is the lower-collision unit (one colliding region - R48, int-p3c's 16196-16260 at int-14b coordinates;
sched/ collides in three - R62/R73/R74, all int-p3c) - but it still has **no movable slice at all**, re-verified
here at current coordinates (this report's grep pattern `cuda|CUDA|Cuda|\.dev\b|device|Device` over each
region's current range): R34 (9700-10370): 38 device lines; R48 (15760-16131): 23; R60 (18732-19340): 13;
R88 (7634-7699): 8 - every region device-coupled, failing the launch-order check p4-unit-1 used, as p4-unit-3's
report struck it and p4-unit-4's re-verified (the counts differ only by this report's broader pattern). The
anchors sit where the map says (map coordinates minus 145 below the move point, minus 141 above it): vram_line
15895 (map 16036), mtp_on 15939 (16080), slot_state 15948 (16089), graphs_stale 9720 (9865), run_head 9772
(9917), stage_verifier 18732 (18873), routed_cudaMalloc 7639. The specific strikes stand: R48's sample lambda
calls R19's unmoved helpers (file_tier_activity, disk_wait_thread_count) and carries the watchdog thread + abort
path; R60's stage_verifier returns a device `strata::core::Verifier&` and the block feeds the device-coupled
slot_yarn/slot_grow_or_end (R62, int-p3c); R88 is the logits buffer's routed_cudaMalloc + the head alias binding;
R34's graphs/head half is device (the review's N4 re-verified the same at unit-4's base). The same choice p4-unit-3's
review accepted (its N4) and p4-unit-4's review confirmed (its N1): sched/ (M10), not sample/ (M9).

The slice: **prompt_pool_of** - the map's R38 first anchor (map 11922 = current 11777, verified: 11922 - 145),
the layer split's prompt-path pool choice, which main() held as a `[&]` lambda:

    auto prompt_pool_of = [&](size_t st) { return st < prompt_pool.size() ? prompt_pool[st] : &pool; };

Why this slice and not R38's other two anchors (the map's R38 row lists prompt_pool_of 11922, init_prompt_paths
11923, own_fits 11963): init_prompt_paths and own_fits are device (sp.init over a stream + device cache slot,
the OnDevice guard, device_slot) - p4-unit-4 struck them, and that strike stands. The region is a cluster, not a
monolith: the selector lambda itself is device-free (one ternary - a size compare, a vector index, an address-of;
zero cuda names, mechanical grep of the moved text), collision-free (zero hunks from any of the 7 active branches
over its lines at int-14b coordinates 11921-11945, 18991-18992, 20912-20913 - the hunk scan of all 7 branch
diffs, plus the merge simulations of section 6), and self-contained (a pure function of two references). p4-unit-4's
open question named R38/R61/R63/R71 as "device-coupled" - true of their remainders, which is exactly why the
selector was missed and why it is this unit's slice.

The survey (what else was struck, and why - every candidate read in full before the choice):

| candidate | struck because |
|---|---|
| R31 remainders (slot_drop, the carve loop) | device + control flow; the batch_slot_reclaim IIFE has no captures to move |
| R38 init_prompt_paths / own_fits | device (sp.init over stream + device cache; p4-unit-4's strike, re-verified) |
| R61 regroup / landed | device via batch_launch_ready |
| group_active / lane_in | main()-local BSlot type barrier |
| stage_quiet | passed to slot_yarn/slot_grow_or_end inside R62 (int-p3c collision) |
| R63 pump | device (cudaGetDevice) |
| R71 deeper / sync_stages / read | device + the stages barrier |
| R34 head | device |
| R48 sample | calls R19's unmoved helpers |
| R60 stage_verifier | file-local GpuStage barrier + device Verifier& |
| R88 logits block | routed_cudaMalloc |

## 2. The move (4185c9968f)

Verbatim, explicit state struct, separate from any cleanup (the plan's rule; p4-unit-3/4's method).

**The struct** (include/strata/sched/group_policy.hpp, 69 -> 93 lines): `PromptPoolState` - the two locals the
lambda's `[&]` captured: `const std::vector<strata::kernels::cpu::ExpertPool*>& prompt_pool` (main()'s vector -
the stage pools are push_back'ed into it after the construction point, and the reference sees every later push,
as the capture did) and `strata::kernels::cpu::ExpertPool& pool` (main()'s engine pool, the 8309-8310 declaration -
non-const, no shadow between 8310 and 11777, awk-verified). Built in main() at the lambda's exact position
(generate.cpp 11777 -> the 4-line pointer comment + the construction, 31,265 -> 31,269 lines, +11/-7), so every
scope that saw the lambda sees the struct: the 6 call sites are the same statements in the same positions with
the same conditions - 11795/11804 inside init_prompt_paths (`[&]`, defined after the construction point),
18850/18851 in main()'s body directly (stage_pool_note ends at 18755), 20771/20772 inside read_share_set
(`[&]`) - only the callee's qualification changed and the struct rides along as the new argument. The header gains
`<cstddef>`/`<vector>` and a forward declaration of ExpertPool (`namespace strata::kernels::cpu { class ExpertPool; }`,
prefill.hpp:30's own shape) - the selector never constructs or destroys a pool, so the header stays device- and
pool-free; the .cpp needs no new include (address-of and operator[] over an incomplete type suffice).

**The body** (src/sched/group_policy.cpp, 69 -> 76 lines): the lambda's one-line statement with only the three
capture reads rewritten through the struct - `prompt_pool.size()` -> `pools.prompt_pool.size()`,
`prompt_pool[st]` -> `pools.prompt_pool[st]`, `&pool` -> `&pools.pool` - plus the signature (explicit return type
`strata::kernels::cpu::ExpertPool*`, the state struct as the first parameter, the size_t parameter keeping its
`st` name) and the re-indent (8 -> 4). Diffed mechanically against the base (scratch/p4/check_verbatim_ppo.py,
the base line saved pre-move in scratch/p4/base_ppo_lambda.txt): **clean** - the moved body is byte-identical
modulo exactly those disclosed rewrites.

**The test** (src/sched/group_policy_test.cpp, 213 -> 241 lines): +5 checks (29 in source; 28 compile on this
non-HIP build - the #else guard arm's one stays excluded, as p4-unit-3/4's). The arms build real ExpertPools
(the cores constructor, `ExpertPool(std::vector<int>{}, true, 0)` - one unpinned worker each; SAGUARO_POOL_SPIN_US=0
the test knob so they park without the 20 ms spin, unset after) and pin: the fallback arm (an empty prompt_pool
list answers the engine's pool for every index), and the live-reference arm - the state's vector reference sees the
push_backs the `[&]` capture saw: before the push the engine's pool answers, one push and stage 0's pool answers
while stage 1 still falls back, two pushes and stage 1 answers while stage 2 (== size) still falls back. The
pools' destructors join their workers (the library's own stop/publish path); env state clean (the knob set and
unset inside the arm; the two batch names untouched). No test weakened: additive, the suite count unchanged at 131.

**The CMake change** (engines/qfn/CMakeLists.txt, +4/-1): the test seat gains
`target_link_libraries(group_policy_test PRIVATE strata_kernels_cpu)` - the test builds ExpertPools, so it links
the CPU pool library. strata_kernels_cpu is defined below the seat (~2365 vs ~2151): the forward target name
resolves at generate time (CMake stores the name; verified at configure - build.ninja's object-order dependency
for group_policy_test includes cmake_object_order_depends_target_strata_kernels_cpu, and the link line carries
the archive). Unlike p4-unit-4 (no CMake change at all), this move's CMake surface is one PRIVATE link line on
the test executable - no engine library, no kernel target, no compile flag, no file list changes.

**Lifetime** (the question p4-unit-4's move had to answer for its own struct, answered the same way here): the
struct is const, aggregate-initialized in declaration order at the lambda's position; `prompt_pool` is declared
one line above (11776) and the vector's later push_backs (the stage pools starting ~18842, the read_share_set
path at 20771) are seen through the reference live, as the capture saw them; `pool` (8309) outlives every call
site; no static-init issue (all inside main()). The merged-output sanity checks (section 6) confirm both the
struct and all 6 qualified call sites survive the merges with the active branches.

## 3. Tests (CPU only, the plan's named checks, one at a time)

| check | command | result |
|---|---|---|
| baseline configure | `cmake -S engines/qfn -B scratch/build-p4u5-base -G Ninja -DSAGUARO_BUILD_TESTS=ON` (CUDA off - no nvcc/hipcc on this host; cmake 3.31.6, ninja, g++ 14.2.0) | rc 0 |
| baseline build | `cmake --build scratch/build-p4u5-base` | rc 0 (the first attempt was interrupted by the tool session at 128/325 - disclosed; resumed to completion, all targets linked) |
| baseline ctest | `ctest --test-dir scratch/build-p4u5-base -j4` | **129/131** - the 2 failures are this host's known env pair: pool_tasks_test #101 (Timeout 180.15 s), pool_cores_test #118; 4 GPU-gated skips (#112 expert_multi_test, #114 native_hadamard_test, #115 tq_cpu_parity, #116 tq_cpu_parity_avx2) - one for one with p4-unit-4's baseline |
| generate.cpp syntax check (pre-move) | `g++ -std=c++20 -fsyntax-only -DSTRATA_VERSION='"1.3.10"' -I scratch/p4/stub -I engines/qfn/include -I engines/qfn/metal/include -I runtime/mem/include engines/qfn/src/program/generate.cpp` | rc 0, zero output (the stub: a copy of engines/qfn/metal/include/metal_compat/cuda_runtime.h + the CUDART_VERSION 12060 define - p4-unit-1/2/3/4's method) |
| post-move configure | the same configure into scratch/build-p4u5-base | rc 0 - the forward target name resolves (object-order dependency verified in build.ninja) |
| post-move build (incremental) | `cmake --build scratch/build-p4u5-base` | rc 0, zero warnings |
| post-move build (fresh, full) | `cmake -S engines/qfn -B scratch/build-p4u5-new ...` + `cmake --build` (log: scratch/p4/build-new.log) | rc 0 (**325/325** steps; zero warnings - `grep -ci warning` over the log: 0) |
| the unit test (the moved code's) | `./scratch/build-p4u5-base/group_policy_test` | **OK, rc 0** - 28 of 29 source checks compiled on this non-HIP build (the #else guard arm's one stays excluded); the three "saguaro generate: --batch-groups auto:" stderr lines are the resolve_groups_auto arms' said lines (unchanged from p4-unit-4); the new arms print nothing |
| the moved code's neighbours | `ctest -R 'group_policy_test\|batch_groups_test\|registry_test\|draft_glue_test'` | 4/4 passed - draft_glue_test #50, registry_test #51, group_policy_test #52, batch_groups_test #85 |
| post-move ctest (incremental dir) | `ctest --test-dir scratch/build-p4u5-base -j4` | **129/131** - the same set one for one |
| post-move ctest (fresh dir) | `ctest --test-dir scratch/build-p4u5-new -j4` | **129/131** - the same set one for one |
| generate.cpp syntax check (post-move) | the same command | rc 0, zero output (the edited 31,269-line TU compiles clean - the only compile gate for this TU on this host: the strata target is GPU-gated, CMakeLists ~1266, so generate.cpp is not in the CPU-only build) |
| verbatim check | `python3 scratch/p4/check_verbatim_ppo.py` | clean - the moved body byte-identical modulo the 4 disclosed rewrites (signature + 3 capture reads + re-indent) |
| source-text pins | `grep -rln 'prompt_pool_of\|PromptPoolState\|prompt_pool_state'` over serve/ tools/ tests/ engines/qfn/tests/ runtime/ | **none** (rc 1) - no test or tool names the moved code |
| launch-trace test | `grep -rl 'launch.trace\|launch.order\|kernel.order'` over tests/ engines/qfn/tests/ serve/ tools/ | **0 matches** - the check the plan asks for does not exist in this tree (as p4-unit-1/2/3/4 re-verified); the substitute arms are section 4 |

tools/test_repeatable_switches.py's recursive SRC scan surface (its line 25 READ pattern matches
`env_put("SAGUARO_...")` too): unchanged - the test's new `env_put("SAGUARO_POOL_SPIN_US", "0")` adds no new
switch name (the name is already read under engines/qfn/src by pool.cpp:755/929 and already classified, in
NEUTRAL at the tool's line 504; the first-file mapping stays pool.cpp - kernels/ sorts before sched/), and
p4-unit-3's two names (the test's existing env_put calls) are untouched. No env read moved with the code
(prompt_pool_of reads none), so the env-ban surface is unchanged. serve/qfn_engine.py and
engines/qfn/serve/server.py: 0-line diffs - tools/saguaro/extract_qfn_engine.py is not owed. No generated file
in the diff. No out-of-repo paths in the code diff; no secrets.

## 4. The launch-order check the plan asks for

**No launch-trace test exists in this tree** (re-verified as p4-unit-1/2/3/4 did - the grep above, 0 matches).
What was checked instead, for "no kernel launch order changes" - p4-unit-1's three arms:

1. The moved body contains no kernel launch, no CUDA call and no device interaction at all: one ternary - a
   size_t compare against `pools.prompt_pool.size()`, a `pools.prompt_pool[st]` vector index, a `&pools.pool`
   address-of. Zero cuda names in the moved text (mechanical). They cannot reorder a launch.
2. The 6 reference lines are the same statements in the same positions with the same conditions - only the
   callee's qualification changed and the state struct rides along as the new argument; the diff was reviewed
   hunk by hunk (`git show 4185c9968f`, generate.cpp +11/-7: -1 the lambda line, +5 the 4-line pointer comment
   + the struct construction, the 6 call lines rewritten in place - nothing else).
3. No compile flag, kernel source, or kernel-target input changed: the move's only CMake change is the test
   executable's added PRIVATE link of the existing strata_kernels_cpu library (section 2) - no engine library,
   no kernel target, no file list, no flag; the moved code is in no kernel target by construction (a sched/
   library function the engine binary calls through). G0's criterion holds; the card-side G0 confirmation is
   the manager's (section 5).

## 5. GPU work owed to the manager (listed, not run)

1. The `strata` target's real builds with the moved file: CUDA (nvcc), HIP (hipcc), Metal (macOS - no macOS on
   this host; the file list is UNCHANGED this move - no new file, group_policy.cpp is already on the Metal host
   list from p4-unit-3), the gfx906-HIP-compat arm, Windows clang-cl (P4 item 2's rule - prompt_pool_of is plain
   C++20, no intrinsics; the new test arms use the file's existing `_WIN32`-guarded `_putenv_s`/`setenv` pair and
   the ExpertPool cores constructor, which the Windows CI already builds for pool_tasks_test/pool_cores_test).
2. G0 on the CUDA/HIP arms (G1 not owed - no numerics, no kernel change).
3. group_policy_test on a HIP build: the 5 new arms are build-invariant (prompt_pool_of carries no `#if` and no
   env read; the ExpertPool cores constructor is the same library code on every build) - only the pre-existing
   #else guard arm's one check is build-dependent, unchanged from p4-unit-3/4.
4. The host-env pair's card-side status (pool_tasks_test Timeout + pool_cores_test - this host's known pair,
   one for one across p4-unit-3/4/5's baselines and post-moves).

## 6. Expected conflicts per active branch

Simulated at the branches' CURRENT tips with `git merge-tree --write-tree HEAD <branch>` (git 2.47.3; the whole
tree merges, so every file is covered, stronger than p4-unit-4's per-file merge-file): **all 5 files this move
touched merge CLEAN against all 7 tips** - zero conflict blocks in any of them:

| branch (tip) | this move's 5 files | whole-tree conflicts | notes |
|---|---|---|---|
| p3-mem-thread-pregrow (be862213df) | clean | REVIEW-RESULT.md | pre-existing (also at p4-unit-4's tip e21c0c1adb - verified); their generate.cpp hunks miss 11921-11945/18991-18992/20912-20913 (the hunk scan) |
| p3-pause-engine (5b194aeeb2) | clean | REVIEW-RESULT.md | pre-existing; same generate.cpp profile as pregrow |
| int-p3c (de328141d3) | clean | REVIEW-RESULT.md | pre-existing; merged generate.cpp sanity-checked: the 6 qualified call sites present, the old lambda gone, the struct present, 32,278 lines, 0 markers |
| p5-conv-identity (3b3f7a5ef8) | clean | REVIEW-RESULT.md | pre-existing; **the tip moved again** (80e7e48b9a -> 3b3f7a5ef8: 876f6f678a the report + 3b3f7a5ef8 the review - docs only, no file this move touched; p4-unit-4's review N3 pattern); merged generate.cpp has both sides (31,387 lines, conv_place present, 0 markers); the branch's N1 Turbo-carry stands |
| p6-kernel-registry (cbe2a44b0c) | clean - **including engines/qfn/CMakeLists.txt** (auto-merged: this move's link line at 2169 + their kernel_registry_test seat at 2285, 0 markers) | REVIEW-RESULT.md + engines/qfn/metal/CMakeLists.txt | both pre-existing (the metal conflict verified at e21c0c1adb: same conflict - it is p4-unit-3's Metal host-list entry vs their registry entry, not this move's) |
| p6-turbo (cc29acaaf1) | clean (touches none of the 5) | REVIEW-RESULT.md | pre-existing (verified at e21c0c1adb) |
| p6-exact-verify (9432360618) | clean | REVIEW-RESULT.md | pre-existing; their single generate.cpp hunk (28648) is ~7,700 lines from the nearest moved line |

The REVIEW-RESULT.md conflict is structural and pre-existing: every unit's review overwrites the shared file, so
any two branches conflict on it at merge time - it exists between p4-unit-4's tip and every branch above, with
or without this move (verified for kernel-registry and turbo at e21c0c1adb). Zero added lines mentioning
prompt_pool_of/PromptPoolState/prompt_pool_state across all 7 branches' diffs (the hunk scans; the pins grep is
section 3).

## 7. Open questions, deviations

1. **The report's tracking status** (the plan's "untracked" note vs the run instruction's "write and commit it"):
   committed per the run instruction, force-added past the shared info/exclude that names REPORT-p4-unit-5.md
   (line 1797; git's own check-ignore confirms) - the house way (REPORT-p4-unit-1/2/3/4.md's precedents;
   p4-unit-4's review N2 accepted the same). The tracking status is the only deviation.
2. **The unit choice** (sched/ M10, not sample/ M9 the lower-collision unit): sample/ has no device-free movable
   slice (section 1, re-verified at current coordinates) - the same choice p4-unit-3's review accepted (N4) and
   p4-unit-4's review confirmed (N1).
3. **The CMake change** (the test seat's strata_kernels_cpu link): p4-unit-4's move had no CMake change at all;
   this move's test arms build ExpertPools, so the test executable links the CPU pool library. The forward target
   name resolves at generate time (verified, section 2) - and the merged-CMake simulation against
   p6-kernel-registry (the one branch touching CMakeLists) is clean (section 6).
4. M10's next slice is the manager's call: R38's remainders (init_prompt_paths, own_fits) are device; R61/R63/R71
   are device-coupled; R62/R73/R74 carry int-p3c's hunks. The selector's move leaves R38's device half as the
   region's only residue.
5. The split-map branch is still not in this history (the map + report read via git show; copies in
   scratch/P4-SPLIT-MAP.md, scratch/REPORT-p4-split-map.md).
6. The three sched files' pre-existing missing EOF newlines preserved as-is (p4-unit-4's review N4, next-cleanup).
7. The p5-conv-identity tip moved again during this unit (docs only; section 6) - whoever merges that branch
   carries the N1 Turbo-carry as before.

## 8. Rules checked

No GPU, no engine, no nvidia-smi (the GPU-owed list confirmed, not run); worktree containment (relative paths
only; scratch/p4/ for the stub, the base lambda line, the verbatim script, the merged outputs, the build log;
scratch/build-p4u5-base + scratch/build-p4u5-new for the builds); one commit per step with named-path adds
(never git add -A - the move commit adds exactly the 5 changed files; the report commit will add exactly this
file); no git stash, no pkill -f/pgrep -f, no cd outside the worktree; the plan's named tests run one at a time
(build, ctest, the launch-order check's substitute arms); no test weakened (additive +5 checks, the ctest suite's
count unchanged at 131, nothing answered -> refused); no sub-agents; no questions asked; no Co-Authored-By /
Claude-Session / Assisted-by lines; serve/qfn_engine.py + server.py 0-line diffs (the extract tool not owed);
no generated file in the diff; no secrets; no out-of-repo paths in the code diff.