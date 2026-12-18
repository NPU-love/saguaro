# REPORT-p4-unit-4 - P4 item 1, fourth step: the next unit out of QFN main() (moves only) - sched/ (M10), R31's auto-resolution, moved

PLAN-p4-unit-4. Base: p4-unit-3's reviewed tip `763461417d` (int-14c `3e8b7b5176` + the three prior units'
move/report/review commits; generate.cpp 31,278 lines at this base). Host: this worktree. **CPU only - no GPU, no
engine run, no nvidia-smi.** One move commit (`3447e0182f`); no cleanup commit was needed (the move forced none).

## 1. The unit, and why (the plan's scope: sample/ or sched/, per the map)

**The plan scopes this unit to sample/ (the map's M9) or sched/ (M10). The unit moved is sched/ (M10), its next
slice after p4-unit-3's R31 pure half: region R31's auto-resolution - `resolve_groups_auto`, the third R31 lambda,
the --batch-groups auto answer's write-back and its one saying.** sample/ is the unit with FEWER colliding regions
(one, R48) but it still has **no movable slice at all** - every one of its regions is device-coupled, failing the
launch-order check p4-unit-1 used, exactly as p4-unit-3's report struck it and that report's review (N4) confirmed.
sched/ collides in three regions (R62/R73/R74, all int-p3c) but R31's remaining half is collision-free, device-free
and self-contained. The per-branch re-rating at the CURRENT branch tips and the per-region evidence below.

### 1.1 The plan's two candidates, rated against the seven active branches at their current tips

Per-branch diff of `engines/qfn/src/program/generate.cpp` vs the merge-base (the p3 branches and int-p3c at int-14b
`8136ddd990` itself - the map's coordinates; p5-conv-identity at `ad5fbaaaa5`, p6-exact-verify at `3a4977c09b`, both
of which carry int-14b's generate.cpp). The generate.cpp diffs are byte-for-byte the profiles p4-unit-3 measured -
the branch tips since moved only in docs (p3-mem-thread-pregrow's new commits land the pregrow wiring in
layer.cpp/layer.hpp with a 0-line generate.cpp diff - its sixth review re-verified that) - re-measured here at the
tips `be862213df` / `5b194aeeb2` / `de328141d3` / `8bb967ed0e` / `cbe2a44b0c` / `cc29acaaf1` / `9432360618`:

| Branch | generate.cpp diff | Hunks in sample/'s regions? | Hunks in sched/'s regions? |
|---|---|---|---|
| p3-mem-thread-pregrow | +691/-201 | none (R34/R48/R60/R88 clean; nearest 7716-7721 = R32) | none in R38/R61/R62/R63/R71/R73/R74 |
| p3-pause-engine | +691/-201 (identical diff) | none | none |
| int-p3c | +1514/-505 | **R48: 16196-16260** (the sample lambda's own tail - M9's only collision) | **R62: 19643-19648** (inside pump), **R73: 23413-23418**, **R74: 23850-23952** (tail) |
| p5-conv-identity | +118/-0 (the conv_place lambda + its call sites) | none (hunks 167-172 ... 24794-24799) | none |
| p6-kernel-registry | does not touch generate.cpp (registry header/cmake/tomls + the two CMakeLists) | - | - |
| p6-turbo | does not touch generate.cpp nor any engines/qfn file (serve/, tools/, saguaro.py, docs) | - | - |
| p6-exact-verify | +3/-2 (comment-only, 28648-28655, inside R82) | none | none |

**sample/ (M9) - collision-free regions: R34, R60, R88; colliding: R48 (int-p3c).** None movable - re-verified
here at this base's coordinates (device-line counts by grep over each region's range): R34 (the graphs/head half:
`run_head` 9785, `put_input` 9811, `res_put` 10184 - 35 device lines: lm_head/native_head.run kernel passes,
embed_row + cudaMemcpyAsync + device_sync, session_capture graphs, the cudaFree/cudaMemcpy residue copy);
R48 (the watchdog sampler: `vram_line` 15904, `mtp_on` 15948, `slot_state` 15957, `sample` 16012 - 15 device lines:
session_bytes/vram_bytes sizing, the watchdog std::thread + abort path); R60 (the verdicts: `stage_verifier` 18741,
`fl_verdict` 18976, `pm_verdict` 19056, `pm_collect` 19290 - 17 device lines: vk.copy_logits/nonfinite_in/batch_out,
cudaEventCreateWithFlags/cudaMemcpyAsync, the slot_mtp prefill/draft_launch calls, the unmoved slot_end/
lane_take_stop callees); R88 (7634-7681: the logits buffer's `routed_cudaMalloc` 7639 + its DeviceNote, the
prefill-head-alias binding 7646-7670, the additional contexts' `RemoteExperts::preflight` + `return 1` 7671-7681 -
device setup and main()'s exits). A moved body with those device calls fails the
launch-order check's first arm - the same wall p4-unit-2 struck spec/'s remainders over and p4-unit-3 struck
sample/ over.

**sched/ (M10) - collision-free regions: R31 (7014-7200 at int-14b), R38, R61, R63, R71; colliding: R62, R73, R74
(all int-p3c).** p4-unit-3 moved R31's pure half (batch_groups_for + slots_in_windows). Movable now:

- **R31's auto-resolution - `resolve_groups_auto` (int-14b 7124-7141; this base 6975-6992)**: the third R31 lambda -
  it calls `batch_groups_for` (the moved adapter), writes the auto answer back to `o.batch_groups`, and says it to
  stderr ONCE through the `groups_said` latch (the second call, once the slots that fit are known, says nothing
  new). No device, no kernel, no clock, no env read of its own (the two env reads are inside batch_groups_for,
  moved in p4-unit-3 and untouched); the only I/O is three `fprintf(stderr)` branches - as p4-unit-2 moved (its four
  refusal messages). The region's other pieces stay: `slot_drop`/`bslot_ss` (device session carves - OnDevice/
  cudaFree/munmap, 7023-7036 and the carve loop), the batch_mtp validation block + the clamp block + the serve-
  needs-batch `return 2` (main()'s control flow), the Mac clamp.
- R38 (`init_prompt_paths` 11791): `OnDevice` + `Prefill::init` per stage + `cudaMemGetInfo` (`own_fits` 11831) -
  device setup (grep-verified here). R61 (`regroup` 19350): `stage_verifier(k).batch_launch_ready` -> cudaEventQuery,
  `end_slots_vram` calls the unmoved `slot_end` - device. R63 (`decode_turn` 19764): `pump` + `cudaGetDevice`
  (`add_main_streams` 19796) - device. R71 (`sync_stages` 22027): OnDevice + `device_sync` + cudaStreamSynchronize
  - device. R62 (pump 19426): the step loop itself - every stage's launch - and int-p3c's hunk. R73/R74: the
  read-beat gate + `adm_run` (23470: cudaGetDevice, batch_serve, threads) - and int-p3c's hunks.

So sched/ is the plan's two candidates' only unit with a slice that is collision-free AND device-free AND
self-contained - and R31's auto-resolution is p4-unit-3's own named next slice (its open question 2: "resolve_groups_
auto is M10's next slice, with a lifetime answer needed"), the lifetime answer this move supplies (section 2.2).
sample/ is documented above as the lower-collision unit that has nothing to move - the plan's fallback, as
p4-unit-2 ran it for spec/ and p4-unit-3 for sample/ (whose review's N4 accepted the same choice).

### 1.2 Why R31's auto-resolution specifically (the move's own check)

R31's map range (7014-7200 at int-14b) carries **zero hunks from all seven branches** (nearest: the p3 branches'
and int-p3c's 5080-5085 and 7716-7721; p5-conv-identity's hunks all sit at 167-172 and 16664+; p6-exact-verify's at
28648), and **no branch adds, removes or edits a `resolve_groups_auto`/`groups_said` name** (verified per branch:
0 added lines mentioning either across all five generate.cpp-touching branches; p6-kernel-registry/p6-turbo do not
touch generate.cpp). The lambda's SECOND call site (int-14b 7362 - this base 7213, inside the slot carve's else
branch, R32's range but the same lambda) is equally untouched: zero hunks at 7362 from any branch (nearest int-p3c
7716-7721), and again zero name edits. The two call sites (this base 6993 and 7213) are the only callers in the
tree (grep: no other reference to `resolve_groups_auto`/`groups_said` in generate.cpp, and none anywhere in
serve/, tools/, tests/, engines/qfn/tests/, runtime/ - the moved names have no source-text pin, section 3).

## 2. What moved (the move commit `3447e0182f`)

| What | From (this base) | To | Lines |
|---|---|---|---|
| `resolve_groups_auto` (R31 - the --batch-groups auto answer's write-back + its one saying, the latch) | generate.cpp's main(), 6975-6992 | `engines/qfn/src/sched/group_policy.cpp` + `include/strata/sched/group_policy.hpp`, as `strata::sched::resolve_groups_auto(const GroupsAutoState&)` | 18 |
| `GroupsAutoState` - the explicit state struct the lambda's `[&]` captures became | new (the captures were implicit) | the header; built in main() at 6979 (pointer comment 6975-6978: after `groups_said`'s declaration 6974, where the lambda was) | +4 in the header |
| generate.cpp | - | the 18 moved lines deleted + the first call line rewritten qualified (6993 -> 6980) + the second call line rewritten qualified (7213 -> 7200, its comment kept) + the 4-line pointer comment | +7/-20 |
| `engines/qfn/src/sched/group_policy.cpp` | - | `#include <cstdio>` (the said lines the moved body carries) + the moved function | +20/-0 |
| `engines/qfn/include/strata/sched/group_policy.hpp` | - | the file's head note extended (the fourth unit joined the file) + `GroupsAutoState` + the declaration | +22/-1 |
| `engines/qfn/src/sched/group_policy_test.cpp` | - | 3 new arms, 7 new check calls (build-invariant, section 3) + the head note extended | +52/-2 |

generate.cpp: 31,278 -> 31,265 lines. **No CMake change** - `strata_sched`, its `${_strata_gpu_runtime_target}`
link and the `group_policy_test` seat all exist from p4-unit-3, and no new file was added (the smaller conflict
surface than p4-unit-3's move: only generate.cpp is mergeable with the active branches, section 6). The namespace
is `strata::sched` - the tree's convention (p4-unit-3's open question 1 stands: a rename to whatever ARCH names
the unit is a change, flagged not made).

### 2.1 Verbatim: the mechanical check and every disclosed rewrite

The body was diffed mechanically (`scratch/p4/check_verbatim.py`): the pre-move lambda (saved at
`scratch/p4/base_rga_region.txt`) plus exactly the disclosed rewrites below, re-indented -4 (main()'s 8-space
lambda body -> the namespace's 4-space free function), equals the new function's body byte-for-byte - **clean, 18
lines**. The disclosed rewrites - the capture reads going through the state struct, the plan's own "(explicit state
struct for the captured locals)"; 11 capture reads in total:

- signature: `auto resolve_groups_auto = [&] {` -> `void resolve_groups_auto(const GroupsAutoState& st) {` (the
  lambda's returns are all bare `return;` - void, as the deduced type was);
- `strata::sched::batch_groups_for(group_policy, batch_mtp)` -> `batch_groups_for(st.policy, st.batch_mtp)` (2
  reads; the qualification drops - same file, same namespace);
- `o.batch_groups` -> `st.batch_groups` (1 write); `groups_said` -> `st.groups_said` (2: the latch read, the
  write); `o.batch` -> `st.batch` (6 reads: the three said branches' two each - read, never written).

Everything else - the `from_auto` early return, the latch's early return and its comment, the three fprintf
branches with their format strings and arguments, the `serial_what` calls - is the moved text. The 4-line block
comment (6970-6973) STAYED in generate.cpp: unlike p4-unit-3's slots_in_windows doc comment, which sat immediately
above the lambda declaration and moved with it, this one sits above `int groups_said = 0;` - it documents the
latch + block that stay (its "said once" is the latch's contract, visible at the call sites); the moved function's
contract is documented in the header (new prose, as p4-unit-3's header docstrings were).

### 2.2 The state struct, and the lifetime answer (p4-unit-3's open question 2)

`GroupsAutoState` carries the five things the moved body touches: `const GroupPolicy& policy` (the struct
batch_groups_for runs over - built at 6904-6905, alive at the new struct's construction point and at both call
sites, to the scope's end), `const bool& batch_mtp` (no write after 6925 - verified: the only writes are 6893/
6895/6899/6925, all before the construction point; the reference sees every mutation exactly as the capture did),
`int& batch_groups` (the auto's write-back - the validation block's 6994-6997 and the carve's 7216 writes are seen
through the reference, as the capture's), `int& batch` (read-only in the body; the between-calls writes 7193/7212
are seen live), `int& groups_said` (the latch itself).

**The lifetime answer p4-unit-3 needed:** its open question 2 framed the problem as "hoist the latch to the struct's
construction point (a change to main()'s declaration order) or a pointer member" - both rewrites beyond a verbatim
move - because it framed the struct as GroupPolicy extended. The answer used here avoids both: the auto's state is
its OWN struct, built where the lambda was (6979), immediately after `int groups_said = 0;` (6974) - the latch is
declared before the struct that references it, GroupPolicy stays untouched at its earlier construction point (the
validation block needs batch_groups_for at 6913, before the latch exists), and main()'s declaration order does not
change by one line. The references bind the same locals the `[&]` capture had; every mutation between the two call
sites (o.batch_groups at 6997, o.batch at 7193/7212, the latch itself) is seen through them, as the capture saw it.

No behaviour change: same code, same call order, same two call sites; no moved body touches a device, a kernel or
a clock (section 4); G0's premise holds: **no compile flag or CMake input changed anywhere this move** (no CMake
diff at all - the library, its runtime-target link and the test seat are p4-unit-3's), so the kernel targets are
byte-identical inputs. No locks, no threads, no stdout added (the three fprintf(stderr) statements are the moved
ones at the moved call path; the env-ban surface is unchanged: no env read moved - the two reads are inside
batch_groups_for, untouched, still in group_policy.cpp).

## 3. Tests run and their results (CPU only, one at a time)

| What | Command | Result |
|---|---|---|
| baseline configure + build (pre-move) | `cmake -S engines/qfn -B scratch/build-p4u4-base -G Ninja -DSAGUARO_BUILD_TESTS=ON` (CUDA off - no nvcc/hipcc on this host) + `cmake --build` | configure rc 0; full build rc 0 (325/325 steps, zero warnings) |
| baseline ctest (pre-move) | `ctest --test-dir scratch/build-p4u4-base -j4` | **129/131** - the 2 failures are this host's known env pair: pool_tasks_test (180 s timeout), pool_cores_test; 4 GPU-gated skips (expert_multi_test, native_hadamard_test, tq_cpu_parity, tq_cpu_parity_avx2) - one for one with p4-unit-3's baseline |
| generate.cpp syntax check (pre-move) | `g++ -std=c++20 -fsyntax-only -DSTRATA_VERSION='"1.3.10"' -I scratch/p4/stub -I engines/qfn/include -I engines/qfn/metal/include -I runtime/mem/include engines/qfn/src/program/generate.cpp` | **rc 0, zero output** (the stub: a copy of `engines/qfn/metal/include/metal_compat/cuda_runtime.h` + the `CUDART_VERSION 12060` define the fake stub carries - p4-unit-1/2/3's method; the stub's missing-define error reproduced first, then fixed, rc 0) |
| post-move build (fresh, full) | `cmake -S engines/qfn -B scratch/build-p4u4-new ... -DSAGUARO_BUILD_TESTS=ON` + `cmake --build` | rc 0 (325/325 steps; group_policy.cpp + group_policy_test compile clean, zero warnings) |
| the unit test (the moved code's) | `./scratch/build-p4u4-new/group_policy_test` | **OK, rc 0** - 23 check calls compiled on this build (24 in source; the `#else` guard arm's one stays excluded, as p4-unit-3's 16-of-17): the 16 prior arms unchanged + 7 new - not-from-auto writes nothing (batch_groups + latch untouched, batch read-never-written); the 0.1.41 default on a two-GPU split with --adapt-async 1 (the serial arm every build shares: the nv read is guarded, adapt_async answers it) writes 1 group back from 9 and latches it; the second call with the same answer says nothing new; SAGUARO_BATCH_MTP_SERIAL=1 between two calls turns the two-group pipeline into the serial answer - a different count, RE-SAID (the latch's differ path). The three "saguaro generate: --batch-groups auto:" stderr lines in the log are the new arms' said lines (AdaptAsync wording, the plain 2-groups wording, BatchMtp wording) - every build shares the arms' expectations (no #if needed: the nv-guarded arm is never the pinned one) |
| post-move ctest (fresh build dir) | `ctest --test-dir scratch/build-p4u4-new -j4` | **129/131** - group_policy_test OK (#52), batch_groups_test OK (#85, the library the moved code calls), registry_test/draft_glue_test OK; the failures are the baseline's env pair one for one; 4 GPU-gated skips |
| post-move ctest (incremental dir) | `cmake --build scratch/build-p4u4-base` + `ctest ... -j4` | build rc 0 (4 steps - the group_policy.cpp recompile + the test relink only); ctest **129/131** - the same set |
| generate.cpp syntax check (post-move) | the same command | **rc 0, zero output** (the edited 31K-line TU compiles clean) |
| verbatim check | `scratch/p4/check_verbatim.py` (base + the disclosed rewrites vs the new body) | clean - 18 lines byte-identical modulo the rewrites |
| source-text pins | `grep -rln` of the moved names (`resolve_groups_auto`, `groups_said`, `GroupsAutoState`) over `serve/ tools/ tests/ engines/qfn/tests/ runtime/` | **none** (rc 1) - no test or tool names the moved code; no env name moved, so `tools/test_repeatable_switches.py`'s recursive SRC scan surface is unchanged (its two names, p4-unit-3's section 3, are untouched) |
| launch-trace test | `grep -rl 'launch.trace\|launch.order\|kernel.order'` over `tests/ engines/qfn/tests/ serve/ tools/` | **0 matches** - the check the plan asks for does not exist in this tree (as p4-unit-1/2/3 re-verified); the substitute arms are section 4 |

No other test modules were run (the plan names the build, ctest and the launch-order check; nothing outside
engines/qfn changed). The five generated-file checks are not owed: no generated file (wire codecs etc.) is
touched. `serve/qfn_engine.py` and `engines/qfn/serve/server.py`: 0-line diffs - `tools/saguaro/extract_qfn_engine.py`
is not owed. No test weakened: the test change is additive (+7 checks into the existing group_policy_test; the
ctest suite's count is unchanged at 131 - no new target this time); nothing answered -> refused.

## 4. The launch-order check the plan asks for

**No launch-trace test exists in this tree** (re-verified as p4-unit-1/2/3 did - the grep above, 0 matches). What
was checked instead, for "no kernel launch order changes" - p4-unit-1's three arms:

1. The moved body contains no kernel launch, no CUDA call and no device interaction at all (read + the mechanical
   diff - section 2.1): `resolve_groups_auto` is `batch_groups_for` (the pure adapter: struct fill + the two env
   reads + `batch_groups::resolve` - batch_groups.hpp's own docstring: "Pure (no GPU, no environment read)") + the
   latch's two early returns + three `fprintf(stderr)` branches. Zero cuda names in the moved text (the file's only
   device-adjacent line is the `#if !defined(SAGUARO_USE_HIP)` guard inside batch_groups_for, p4-unit-3's,
   untouched). They cannot reorder a launch.
2. The 2 reference lines are the same statements in the same positions with the same conditions - only the callee's
   qualification changed and the state struct rides along as the new argument; the diff was reviewed hunk by hunk
   (`git show 3447e0182f`, generate.cpp +7/-20: -18 the lambda + the old first-call line, +4 the pointer comment +
   the struct construction + the new first-call line, the second call line rewritten in place with its comment -
   nothing else).
3. No compile flag, kernel source, or kernel-target input changed - **no CMake file changed at all this move**
   (the library, its runtime-target link and the test seat are p4-unit-3's), which is G0's own criterion at its
   strongest; the card-side G0 confirmation is the manager's (section 5).

## 5. GPU work owed to the manager (listed, not run)

1. The `strata` target's real builds with the moved file: CUDA (nvcc), HIP (hipcc - group_policy.cpp's guard view
   is p4-unit-3's, unchanged; the moved function carries no `#if` and no env read, so its view is build-invariant),
   Metal (macOS - no macOS on this host; the file list is UNCHANGED this move, group_policy.cpp is already on the
   Metal host list from p4-unit-3, so no Metal-side change is owed beyond the file's own compile), the gfx906-HIP-
   compat arm (unchanged from p4-unit-3), Windows clang-cl (P4 item 2's rule - `resolve_groups_auto` is plain C++20
   + cstdio, no intrinsics; the new test arms use the file's existing `_WIN32`-guarded `_putenv_s`/`setenv` pair).
2. G0 (build-identical: `.text`/`.rodata` + kernel list equal) on the CUDA and HIP arms - the plan's per-commit
   gate for a flags-unchanged move (this move changes no CMake file at all, so every kernel TU's inputs are
   byte-identical by construction); G1 is not owed (no behaviour path changed) unless the manager wants the
   belt-and-braces run.
3. group_policy_test on a HIP build (its `#else` guard arm - the single-check arm p4-unit-3 added; the 7 new arms
   are build-invariant by design, their expectations recorded in section 3).
4. The pre-existing host-env failures (pool_tasks_test timeout, pool_cores_test; platform_numa_test's documented
   load-flakiness) are this container's NUMA/CPU-pool environment, shown pre-move; a card host should see them
   green or not at all.

## 6. Conflicts expected with each active branch

Three-way merges simulated with `git merge-file` at the branches' CURRENT tips (base = the branch's merge-base
file, ours = post-move HEAD, theirs = the branch tip; logs under `scratch/p4/merge/`). Only generate.cpp is
mergeable with the active branches this move (the three sched files exist only from p4-unit-3 on - no active branch
carries them; and no CMake file changed, so p4-unit-3's metal/CMakeLists conflict surface is not repeated):

| Branch | File | Merge | Detail |
|---|---|---|---|
| p3-mem-thread-pregrow (be862213df) | generate.cpp | **clean (rc 0)** | zero hunks in R31's range or at its second call site (nearest 5080-5085, 7716-7721); anchors shift, no overlap; its new commits land in layer.cpp/layer.hpp (0-line generate.cpp diff) |
| p3-pause-engine | generate.cpp | **clean (rc 0)** | identical generate.cpp diff to the above |
| int-p3c | generate.cpp | **clean (rc 0)** | its hunks all sit outside R31's 7014-7200 and outside 7362 (nearest 7716-7721); its 16196-16260 hunk is sample/'s R48 |
| p5-conv-identity | generate.cpp | **clean (rc 0)** | its 9 hunks (167-172 ... 24794-24799) all sit outside R31's range; its include hunk (167-172) is far from this move's (line 34, p4-unit-3's, unchanged) |
| p6-kernel-registry | (none) | no possible conflict | touches no file this move touched (the two CMakeLists - unchanged this move) |
| p6-turbo | (none) | no possible conflict | touches no file this move touched (serve/, tools/, saguaro.py, docs) |
| p6-exact-verify | generate.cpp | **clean (rc 0)** | comment-only at 28648-28655 (R82) |

The merged outputs were sanity-checked: both qualified call sites present, the old lambda gone, zero conflict
blocks in every merge. One carry for whoever merges p5-conv-identity (p4-unit-3's section 6, unchanged): its
`conv_place` lambda carries UNQUALIFIED `Turbo tb;` (its base :20867) and `turbo_key(tb, key, val);` (:20882) -
the merged tree does not compile until those two lines are qualified (`strata::turbo::`, p4-unit-2's move); this
move does not touch those lines (~13,800 lines below R31's range). One note for whoever merges the split-map
branch (`saguaro/q1-p4-split-map`, still not in this base's history): its line ranges are at int-14b; this move
shrinks generate.cpp by -13 lines net (31,278 -> 31,265) - its anchors re-find fine (the tool), and the map's R31
row is now three-quarters spent (the pure half and the auto-resolution have a home; `slot_drop`/`bslot_ss` and the
main()-flow blocks remain).

## 7. Open questions

1. **The namespace:** `strata::sched` follows the tree's convention (p4-unit-3's open question 1 stands); ARCH's
   target naming for the unit is the target state - a rename is a change, flagged not made.
2. **M10's next slice is the manager's call.** Left in R31: `slot_drop`/`bslot_ss` + the carve loop (device -
   OnDevice/cudaFree/munmap/session_init, the session carves) and the main()-flow blocks (validation, clamp,
   return 2, the Mac clamp - control flow). The collision-free sched/ remainders (R38/R61/R63/R71) are all
   device-coupled (section 1.1) and need the map's section-4 state-struct design (the GpuStage/BSlot splits -
   M11+/M16's work) before a verbatim move; R62/R73/R74 additionally carry int-p3c's hunks. The map's M10 note
   (call sites move now, the grow logic waits for Wave 4) points at R73/R74's call sites eventually - but they are
   not verbatim-movable today. Not decided here.
3. **The 4-line block comment (6970-6973) stayed in generate.cpp** (section 2.1's reason: it sits above the staying
   `groups_said`, documenting the block, unlike p4-unit-3's doc comment which sat above the lambda and moved) -
   disclosed, the reviewer's call whether the house standard prefers it moved.
4. **The split-map branch is still not in this branch's history** (p4-unit-3's open question 4 stands): the map +
   its report were read via `git show` (copies at `scratch/p4/P4-SPLIT-MAP.md`, `scratch/p4/REPORT-p4-split-map.md`,
   untracked) and `ref/P3-JOBS.md` is absent. The manager may want that branch merged first so the next P4 unit
   re-finds anchors with `tools/gen_region_map.py` instead of by hand.
5. **The three sched files' missing EOF newlines** are pre-existing (p4-unit-3's commits landed them without one;
   preserved as-is - adding one would be an out-of-scope change; the p6-exact-verify review's analogous nit is the
   house flag). A next-cleanup item.
6. **The report is committed against the plan's "untracked" note** - the run instruction's ("write it and commit
   it") and the house precedent's (REPORT-p4-unit-1/2/3.md, all force-added past the shared `info/exclude` that
   names them - line 1783 here, via git's own `check-ignore` resolution); the tracking status is the only
   deviation.

## 8. Rules checked / constraints honoured

- **No GPU:** no CUDA/HIP build or test binary, no engine, no `nvidia-smi`. CPU only; the metal_compat stub method
  for the syntax check (the tree's own compile gate for generate.cpp).
- **Worktree containment:** every path relative; nothing outside the worktree read, listed or written (the one
  outside path shown came from git's own `git check-ignore -v` resolution of REPORT-p4-unit-4.md - the house
  precedent's); scratch files under `scratch/p4/` (the stub, the base region, the verbatim script, the merge
  simulations, the logs) and the two build dirs under `scratch/`; no `cd`, no `git stash`, no `pkill -f`/`pgrep -f`.
- **Commits:** one per step (`3447e0182f` the move; this report to follow), `git add` of the named files only,
  never `git add -A`; no Co-Authored-By / Claude-Session / Assisted-by lines.
- **`serve/qfn_engine.py` untouched** (0-line diff), so `tools/saguaro/extract_qfn_engine.py` is not owed.
- **No sub-agents; no questions asked** (unattended); decided and carried through every step of the plan.
- The plan's named tests only, one at a time (section 3: the build, ctest - baseline and post-move, and the
  launch-order check's substitute arms; the moved code's unit test run alone as p4-unit-3 ran it, inside the
  plan-named ctest as well); no test weakened (additive, +7 checks; the suite count unchanged at 131).