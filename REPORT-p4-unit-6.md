# REPORT-p4-unit-6.md - P4 item 1's sixth step: the next unit out of QFN main() (sched/, R61's stage_quiet)

Base: p4-unit-5 (8906fc9a3a). Branch: saguaro/q1-p4-unit-6. Move commit: 34ea2bb086 (4 files, +56/-5).
CPU only throughout: no GPU binary, no engine, no nvidia-smi; the GPU-owed list is section 5 (listed, not run).
Read first: REPORT-p4-unit-5.md + REVIEW-RESULT.md (what moved, the nits N1-N5), REPORT-p4-split-map.md,
the map itself (saguaro/q1-p4-split-map:docs/dev/P4-SPLIT-MAP.md via git show; copies in scratch/p4/).

## 1. The unit and why

The plan scopes this unit to sample/ (the map's M9) or sched/ (M10), the lowest-collision unit per the map.
sample/ is the lower-collision unit (one colliding region - R48, int-p3c's old-coordinate 16199 hunk, 59 lines)
- but it still has **no movable slice at all**, re-verified here at current coordinates (p4-unit-5's grep pattern
`cuda|CUDA|Cuda|\.dev\b|device|Device` over each region's current range): R34 (9700-10370): 38 device lines;
R48 (15760-16131): 23; R60 (18732-19340): 13; R88 (7634-7699): 8 - the counts identical to p4-unit-5's, every
region device-coupled, failing the launch-order check p4-unit-1 used, as p4-unit-3's report struck it,
p4-unit-4's re-verified and p4-unit-5's re-verified again (its review's N3 confirmed). The same choice
p4-unit-3's review accepted (its N4), p4-unit-4's review confirmed (its N1) and p4-unit-5's open question 2
carried: sched/ (M10), not sample/ (M9).

sched/ collides against int-p3c in three regions (R62: the old-19645 hunk = current 19504, inside pump;
R73: the old-23415 hunk = current 23274, inside the cy loop; R74: the old-23853-23980 hunks = current 23712+,
adm_run's tail - all in int-p3c's hunk scan at the merge-base 8136ddd990 coordinates) - but R61's **stage_quiet**
(map range 19482-19557; the lambda at current 19389-19391 = old 19530-19532) is collision-free AND device-free
AND self-contained: the predicate the pump hands slot_yarn / slot_grow_or_end as their quiet question, which
main() held as a `[&]` lambda:

    const std::function<bool(size_t)> stage_quiet = [&](size_t k) {
        return !conc_serving && !in_prompt_read && k < stage_group.size() && stage_group[k] < 0;
    };

Collision-free: zero hunks from any of the 7 active branches over its lines - the definition (old 19530-19532)
sits between int-p3c's 18616 and 19645 hunks and the p3 branches' 18616 and 21575 hunks, and the two consumer
lines (old 19746-19747, inside pump) sit between int-p3c's 19645 and 21575 hunks - and the consumers are not
even rewritten by this move (section 2). Zero added lines mentioning stage_quiet/StageQuietState across all 7
branches' diffs (the hunk scan, per branch). Device-free: one boolean expression - two flag reads, a size
compare, a vector index read; zero cuda names (mechanical). Self-contained: a pure function of three main()
locals (the concurrent-serve flag, the prompt-read flag, the per-stage group table).

The survey (what else was struck, and why - every candidate read in full before the choice):

| candidate | struck because |
|---|---|
| R31 remainders (slot_drop 7010, the carve loop) | slot_drop is device (OnDevice + cudaFree/munmap); the carve loop is control flow + device (the session carving); batch_slot_reclaim (7002) is a getenv IIFE with no captures to move - moving it would move an env read (the env-ban surface) |
| R38 init_prompt_paths (11782) / own_fits (11822) | device (sp.init over a stream + the device cache slot, the OnDevice guard) - p4-unit-4's strike, re-verified |
| R61 regroup (19341) / landed (19352) | device via stage_verifier(k).batch_launch_ready |
| R61 group_active (19373) / R62 lane_in (19577) | main()-local BSlot type barrier (bs[] is vector<BSlot>; BSlot is main's, the map's R51) |
| R61 end_slots_vram (19394) | calls slot_end (R57, unmoved - the p3 branches' old-18533-18616 hunks straddle it) + the BSlot barrier + PGroup; the map flags the region grow-path (M17 waits) |
| R62 pump (19417) | device + int-p3c's hunk (current 19504) |
| R62 pipe_drain (19747) / R63 decode_turn (19755) | depend on pump (the unmoved, colliding callee) |
| R63 add_main_streams (19787) | ConvStreams barrier (the file-scope type, the map's R22, unmoved) + device |
| R71 sync_stages (22018) / read / run / deeper | device (OnDevice, device_sync, cudaSuccess) + the ConvSyncScope / stages barriers |
| R73 the read-beat gate block (22617-22764) | depends on stage_prefill (R68, device, unmoved) |
| R73 ms (22617) | no captures - no state struct (the plan's wording targets the slices with captured locals) - plus Clock is file-local (the anon ns, 550) and it is an obs-leaning timing helper, not a sched/ slice |
| R73 cy_done (23190) | AdmJob barrier (main's struct, 20844) |
| R73 the cy loop (23272+) | int-p3c's hunk (current 23274) |
| R74 adm_run (23461) | int-p3c's hunk (current 23712, its tail) |
| R34/R48/R60/R88 (sample/) | device - the counts above |

p4-unit-5's survey struck stage_quiet as "passed to slot_yarn/slot_grow_or_end inside R62 (int-p3c collision)".
That strike is reconsidered here (section 7.3): the move touches neither the callees nor the consumer lines -
the std::function keeps its name and type, so the two consumers are zero-diff - and the callees' collision lines
are ~800 lines from the moved definition with no textual overlap (the merge simulations of section 6 are clean
against every branch). The predicate's contract is unchanged: whatever int-p3c or a later p3-grow-path does
inside slot_yarn/slot_grow_or_end, it consumes the same predicate object.

## 2. The move (34ea2bb086)

Verbatim, explicit state struct, separate from any cleanup (the plan's rule; p4-unit-3/4/5's method).

**The struct** (include/strata/sched/group_policy.hpp, +21/-1, 93 -> 113 lines): `StageQuietState` - the three
locals the lambda's `[&]` captured, all by const reference (the body reads them only): `const bool& conc_serving`
(main's 19385 declaration - the SAGUARO_PIPED_CONCURRENT flag), `const bool& in_prompt_read` (16696 - the
prompt-read flag) and `const std::vector<int>& stage_group` (18893 - the per-stage group table, -1 when none).
Built in main() at the lambda's exact position (19389 -> the 4-line pointer comment 19389-19392 + the
construction 19393 + the wrapper 19394-19396, 31,269 -> 31,274 lines), so every scope that saw the lambda sees
the struct. The references bind the same locals the capture had and see every later write, as the capture did:
conc_serving's writes at 23501/23512/27107/27110 (the admission and the solo paths), in_prompt_read's at
23483/23515/27169/27258/27347/27350/27356/27359, stage_group's at 19455/19685 (the pump) - all after the
construction point, all seen through the references live. No new include (the header's <cstddef>/<vector> from
p4-unit-5 carry it; the struct holds no pool, no device type - the header stays device-free).

**The body** (src/sched/group_policy.cpp, +7/-0, 76 -> 83 lines): the lambda's one-line statement with only the
three capture reads rewritten through the struct - `conc_serving` -> `st.conc_serving` (x1), `in_prompt_read` ->
`st.in_prompt_read` (x1), `stage_group` -> `st.stage_group` (x2) - plus the signature (explicit `bool` return,
the state struct as the first parameter named `st`, the size_t parameter keeping its `k` name) and the re-indent
(12 -> 4). Diffed mechanically against the base (scratch/p4/check_verbatim_sq.py; the base 3 lines saved
pre-move in scratch/p4/base_sq_lambda.txt): **clean** - the moved body is byte-identical modulo exactly those
disclosed rewrites.

**The wrapper** (generate.cpp +6/-1): the std::function the two consumers take keeps its name and type -
`slot_yarn(b, need, stage_quiet)` / `slot_grow_or_end(b, need, stage_quiet)` at 19610/19611 (the pump's body)
are **untouched**, the smallest collision surface of any unit's move (p4-unit-5 rewrote 6 call lines; this move
rewrites the definition site only - the 4-line pointer comment + the struct construction + the body line
rewritten to the qualified call `strata::sched::stage_quiet(stage_quiet_state, k)`). The wrapper lambda's `[&]`
is the original capture mode; it captures the struct (declared above it, const) by reference.

**The test** (src/sched/group_policy_test.cpp, +22/-3, 241 -> 260 lines): +5 checks (build-invariant by design -
no `#if`, no env read, no pools): the truth table (neither flag, in range, no group on the stage: quiet; past
the table's range: not quiet - the bounds arm; the conc_serving hold: not quiet; the prompt read: not quiet) and
the live-reference arm - the flags and the group-table element written AFTER the construction, seen through the
references without a rebuild, exactly as the `[&]` capture saw them (conc = true after the init; group[1] = -1
after the init). The test header comment gains the unit-6 mention (the house pattern). No test weakened:
additive, the suite count unchanged at 131, nothing answered -> refused.

**No CMake change** (the zero-CMake-surface move, like p4-unit-4): strata_sched + its runtime-target link + the
test seat are p4-unit-3's; the new test arms build nothing beyond plain bools and a vector - no new link, no new
file, no flags. generate.cpp gains nothing on the build side (the include is p4-unit-3's; the strata target is
GPU-gated, so the TU's only compile gate on this host is the syntax check, section 3).

**Lifetime**: the struct is const, aggregate-initialized at the lambda's position; all three locals are declared
above it (19385 / 16696 / 18893), in the same scope, and outlive every consumer (19610/19611 inside pump, called
within the serve scope); the struct is declared before the std::function, so it is destroyed after it; no
static-init issue (all inside main()). The merged-output sanity checks (section 6) confirm the struct and the
qualified wrapper call survive the merges with the active branches.

## 3. Tests (CPU only, the plan's named checks, one at a time)

| check | command | result |
|---|---|---|
| baseline configure | `cmake -S engines/qfn -B scratch/build-p4u6-base -G Ninja -DSAGUARO_BUILD_TESTS=ON` (CUDA off - no nvcc/hipcc on this host; cmake 3.31.6, ninja, g++ 14.2.0) | rc 0 |
| baseline build | `cmake --build scratch/build-p4u6-base` | rc 0 (**325/325** steps; zero warnings - `grep -ci warning` over the log: 0) |
| baseline ctest | `ctest --test-dir scratch/build-p4u6-base -j4` | **129/131** - the 2 failures are this host's known env pair: pool_tasks_test #101 (Timeout), pool_cores_test #118; 4 GPU-gated skips (#112 expert_multi_test, #114 native_hadamard_test, #115 tq_cpu_parity, #116 tq_cpu_parity_avx2) - one for one with p4-unit-3/4/5's baselines |
| generate.cpp syntax check (pre-move) | `g++ -std=c++20 -fsyntax-only -DSTRATA_VERSION='"1.3.10"' -I scratch/p4/stub -I engines/qfn/include -I engines/qfn/metal/include -I runtime/mem/include engines/qfn/src/program/generate.cpp` | rc 0, zero output (the stub: a copy of engines/qfn/metal/include/metal_compat/cuda_runtime.h + the CUDART_VERSION 12060 define - p4-unit-1/2/3/4/5's method) |
| post-move build (incremental) | `cmake --build scratch/build-p4u6-base` | rc 0 (4 steps - group_policy.cpp + the test; generate.cpp is not in the CPU-only build), zero warnings |
| the unit test (the moved code's) | `./scratch/build-p4u6-base/group_policy_test` | **OK, rc 0** - the three "saguaro generate: --batch-groups auto:" stderr lines are the resolve_groups_auto arms' said lines (unchanged from p4-unit-4/5); the new arms print nothing |
| post-move ctest (incremental dir) | `ctest --test-dir scratch/build-p4u6-base -j4` | **129/131** - the same set one for one; group_policy_test #52 OK, batch_groups_test #85 OK, registry_test #51 OK, draft_glue_test #50 OK |
| post-move configure (fresh) | `cmake -S engines/qfn -B scratch/build-p4u6-new ...` | rc 0 |
| post-move build (fresh, full) | `cmake --build scratch/build-p4u6-new` (log: scratch/p4/build-new.log) | rc 0 (**325/325** steps; zero warnings - `grep -ci warning` over the log: 0) |
| post-move ctest (fresh dir) | `ctest --test-dir scratch/build-p4u6-new -j4` | **129/131** - the same set one for one |
| generate.cpp syntax check (post-move) | the same command | rc 0, zero output (the edited 31,274-line TU compiles clean) |
| verbatim check | `/opt/llm/saguaro/.venv/bin/python scratch/p4/check_verbatim_sq.py` | clean - the moved body byte-identical modulo the disclosed rewrites (signature + 3 capture reads + re-indent) |
| source-text pins | `grep -rln 'stage_quiet\|StageQuietState\|stage_quiet_state'` over serve/ tools/ tests/ engines/qfn/tests/ runtime/ | **none** (rc 1) - no test or tool names the moved code (the `pin.stage_quiet` field is strata::program::vlen_pause::In's, vlen_pause.hpp:28 - a different thing, computed inline from stage_group at 19516, untouched) |
| env-read surface | the moved body reads no env (0 getenv lines in the diff; the two in batch_groups_for unchanged); the new test arms add no env_put | unchanged - tools/test_repeatable_switches.py's recursive SRC scan surface is untouched |
| launch-trace test | `grep -rl 'launch.trace\|launch.order\|kernel.order'` over tests/ engines/qfn/tests/ serve/ tools/ | **0 matches** - the check the plan asks for does not exist in this tree (as p4-unit-1/2/3/4/5 re-verified); the substitute arms are section 4 |
| generated-file / engine diff | `git diff --stat` over serve/qfn_engine.py, engines/qfn/serve/server.py, wire/, tuning/ | 0-line diffs - tools/saguaro/extract_qfn_engine.py is not owed; no generated file in the diff; no out-of-repo paths in the code diff; no secrets |

## 4. The launch-order check the plan asks for

**No launch-trace test exists in this tree** (re-verified as p4-unit-1/2/3/4/5 did - the grep above, 0 matches).
What was checked instead, for "no kernel launch order changes" - p4-unit-1's three arms:

1. The moved body contains no kernel launch, no CUDA call and no device interaction at all: one boolean
   expression - two flag reads, a size_t compare against `st.stage_group.size()`, a `st.stage_group[k]` vector
   read. Zero cuda names in the moved text (mechanical). They cannot reorder a launch.
2. The 2 consumer lines are the same statements in the same positions with the same conditions - in fact they are
   **untouched** (the std::function keeps its name and type; the diff is the definition site only: generate.cpp
   +6/-1, the 4-line pointer comment + the struct construction + the body line rewritten to the qualified call).
   The diff was reviewed hunk by hunk (`git show 34ea2bb086`).
3. No compile flag, kernel source, or kernel-target input changed: the move has **no CMake change at all**
   (section 2) - no engine library, no kernel target, no file list, no flag; the moved code is in no kernel
   target by construction (a sched/ library function the engine binary calls through). G0's premise holds at its
   strongest (as p4-unit-4's); the card-side G0 confirmation is the manager's (section 5).

## 5. GPU work owed to the manager (listed, not run)

1. The `strata` target's real builds with the moved file: CUDA (nvcc), HIP (hipcc), Metal (macOS - no macOS on
   this host; the file list is UNCHANGED this move - no new file, group_policy.cpp is already on the Metal host
   list from p4-unit-3), the gfx906-HIP-compat arm, Windows clang-cl (P4 item 2's rule - stage_quiet is plain
   C++20, no intrinsics; the new test arms are build-invariant: no `#if`, no env read, no pools).
2. G0 on the CUDA/HIP arms (G1 not owed - no numerics, no kernel change, no behaviour path changed: the moved
   code is the always-on path).
3. group_policy_test on a HIP build: the 5 new arms are build-invariant - only the pre-existing #else guard
   arm's one check is build-dependent, unchanged from p4-unit-3/4/5.
4. The host-env pair's card-side status (pool_tasks_test Timeout + pool_cores_test - this host's known pair,
   one for one across p4-unit-3/4/5/6's baselines and post-moves).

## 6. Expected conflicts per active branch

Simulated at the branches' CURRENT tips with `git merge-tree --write-tree HEAD <branch>` (git 2.47.3; the whole
tree merges, so every file is covered - p4-unit-5's method), post-move, with a pre-move control run at 8906fc9a3a
to verify every conflict is pre-existing: **all 4 files this move touched merge CLEAN against all 7 tips** - zero
conflict blocks in any of them:

| branch (tip) | this move's 4 files | whole-tree conflicts | notes |
|---|---|---|---|
| p3-mem-thread-pregrow (be862213df) | clean | CMakeLists.txt, REVIEW-RESULT.md, engines/qfn/CMakeLists.txt, serve/server.py, tools/test_gen_tuning_table.py | all pre-existing - the identical set at the pre-move control (p4-unit-5's review N1); their generate.cpp hunks miss 19530-19532/19746-19747 (the hunk scan) |
| p3-pause-engine (5b194aeeb2) | clean | the same set | pre-existing; same generate.cpp profile as pregrow |
| int-p3c (de328141d3) | clean | the pregrow set + config/settings.toml, tools/settings_schema.py, tools/test_settings_schema.py | all pre-existing - the conflict list byte-identical pre/post move (diffed); merged generate.cpp sanity-checked: 32,283 lines, 0 real conflict markers (the 6 `// ====` comment rules are pre-existing source), the struct at 20321 + the qualified wrapper call at 20323 present, the old lambda body gone |
| p5-conv-identity (4403d8b297) | clean | REVIEW-RESULT.md | pre-existing; **the tip moved again during this unit** (0b62a8ef71 -> 4403d8b297: FIX-REPORT.md only - docs/driver-side, the p4-unit-4's review N3 / p4-unit-5's open question 7 pattern); merged generate.cpp has both sides (31,392 lines, 0 markers, the struct at 19405, their conv_place at 20711); the branch's N1 Turbo-carry stands (the unqualified `Turbo tb;` :20867 / `turbo_key(tb, key, val);` :20882 re-verified at the new tip) for whoever merges that branch |
| p6-kernel-registry (cbe2a44b0c) | clean | REVIEW-RESULT.md, engines/qfn/metal/CMakeLists.txt | both pre-existing (the metal conflict is p4-unit-3's Metal host-list entry vs their registry entry, verified at e21c0c1adb by p4-unit-5); engines/qfn/CMakeLists.txt auto-merges (this move touched no CMake) |
| p6-turbo (cc29acaaf1) | clean (touches none of the 4) | REVIEW-RESULT.md | pre-existing (verified at e21c0c1adb by p4-unit-5) |
| p6-exact-verify (9432360618) | clean | REVIEW-RESULT.md | pre-existing; their single generate.cpp hunk (old 28651) auto-merges, ~9,300 lines from the nearest moved line |

The REVIEW-RESULT.md conflict is structural and pre-existing: every unit's review overwrites the shared file, so
any two branches conflict on it at merge time - it exists between p4-unit-5's tip and every branch above, with
or without this move. Zero added lines mentioning stage_quiet/StageQuietState/stage_quiet_state across all 7
branches' diffs (the hunk scan, per branch; the pins grep is section 3).

## 7. Open questions, deviations

1. **The report's tracking status** (the plan's "untracked" note vs the run instruction's "write and commit it"):
   committed per the run instruction, force-added past the shared info/exclude that names REPORT-p4-unit-6.md
   (line 1813; git's own check-ignore confirms) - the house way (REPORT-p4-unit-1/2/3/4/5.md's precedents;
   p4-unit-5's review N2 accepted the same). The tracking status is the only deviation.
2. **The unit choice** (sched/ M10, not sample/ M9 the lower-collision unit): sample/ has no device-free movable
   slice (section 1, re-verified at current coordinates - the counts identical to p4-unit-5's) - the same choice
   p4-unit-3's review accepted (N4), p4-unit-4's review confirmed (N1) and p4-unit-5 carried (open question 2).
3. **p4-unit-5's stage_quiet strike, reconsidered**: its survey struck stage_quiet as "passed to
   slot_yarn/slot_grow_or_end inside R62 (int-p3c collision)". The move touches neither the callees nor the
   consumer lines (the std::function keeps its name - the consumers are zero-diff), the callees' collision lines
   (old 18533-18616, slot_grow_or_end's body) are ~800 lines from the moved definition with no textual overlap
   (section 6: clean against every branch), and the predicate's contract (std::function<bool(size_t)>) is
   unchanged - whatever those callees later do, they consume the same predicate object. Disclosed as a
   reconsidered strike, with the evidence.
4. **The wrapper stays in main()**: the moved function's signature carries the state struct, while
   slot_yarn/slot_grow_or_end take std::function<bool(size_t)> - so main() keeps a 3-line wrapper (the new glue,
   the struct-construction pattern of p4-unit-4/5). Behaviour identical: the wrapper's `[&]` is the original
   capture mode and its body is the single qualified call.
5. M10's next slice is the manager's call: R31's remainders are device/control-flow/env (section 1); R38's
   remainders are device; R61's remainders are device (regroup/landed), barrier-bound (group_active) or
   slot_end-coupled (end_slots_vram) - stage_quiet was R61's only movable slice; R62/R63/R71/R73/R74 carry the
   strikes of section 1.
6. The namespace (strata::sched per the tree's convention - p4-unit-3's question 1 stands).
7. The split-map branch is still not in this history (the map + report read via git show; copies in
   scratch/p4/P4-SPLIT-MAP.md, scratch/p4/REPORT-p4-split-map.md).
8. The three sched files' pre-existing missing EOF newlines preserved as-is (p4-unit-4's review N4,
   p4-unit-5's open question 6, next-cleanup - verified: the hpp/cpp/test still end without a trailing newline;
   the edits inserted before the closing namespace line / the final brace).
9. The p5-conv-identity tip moved again during this unit (docs only; section 6) - whoever merges that branch
   carries the N1 Turbo-carry as before.

## 8. Rules checked

No GPU, no engine, no nvidia-smi (the GPU-owed list confirmed, not run); worktree containment (relative paths
only; scratch/p4/ for the stub, the base lambda, the verbatim script, the merge simulations, the merged outputs,
the logs; scratch/build-p4u6-base + scratch/build-p4u6-new for the builds); one commit per step with named-path
adds (never git add -A - the move commit adds exactly the 4 changed files; the report commit will add exactly
this file); no git stash, no pkill -f/pgrep -f, no cd outside the worktree; the plan's named tests run one at a
time (build, ctest, the launch-order check's substitute arms); no test weakened (additive +5 checks, the ctest
suite's count unchanged at 131, nothing answered -> refused); no sub-agents; no questions asked; no
Co-Authored-By / Claude-Session / Assisted-by lines; serve/qfn_engine.py + server.py 0-line diffs (the extract
tool not owed); no generated file in the diff; no secrets; no out-of-repo paths in the code diff.