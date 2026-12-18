# REPORT-p4-unit-3 - P4 item 1, third step: the next unit out of QFN main() - sched/ (the map's M10), R31's pure half, moved (moves only)

PLAN-p4-unit-3. Base: p4-unit-2's reviewed tip `80ea09b5e8` (int-14c `3e8b7b5176` + p4-unit-1's move/report/review +
p4-unit-2's move/report/review; generate.cpp 31,304 lines at this base - int-14c's 31,429 minus p4-unit-1's net -32
minus p4-unit-2's net -93). Host: this worktree. **CPU only - no GPU, no engine run, no nvidia-smi.** One move
commit (`b896b976b7`); no cleanup commit was needed (the move forced none).

## 1. The unit, and why (the plan's scope: sample/ or sched/, per the map)

**The plan scopes this unit to sample/ (the map's M9) or sched/ (M10). The unit moved is sched/ (M10), its first
slice: region R31's pure half - `batch_groups_for` + `slots_in_windows`.** sample/ is the unit with FEWER colliding
regions (one, R48) but it has **no movable slice at all** - every one of its regions is device-coupled, failing the
launch-order check p4-unit-1 used (a moved body with no device interaction) exactly as p4-unit-2's report struck
spec/'s remaining regions. sched/ collides in three regions (R62/R73/R74, all int-p3c) but its R31 holds a
device-free, self-contained slice that lands whole. The per-branch check and the per-region evidence below.

### 1.1 The plan's two candidates, rated against the seven active branches

Per-branch diff of `engines/qfn/src/program/generate.cpp` vs the merge-base (old-side hunk ranges = the map's
int-14b coordinates; the p3 branches and int-p3c merge-base at int-14b `8136ddd990` itself; p5-conv-identity at
`ad5fbaaaa5` and p6-exact-verify at `3a4977c09b`, both of which carry int-14b's generate.cpp - verified: both
diff -19/+0 against int-14c's, i.e. they predate int-14c's +19):

| Branch | generate.cpp diff | Hunks in sample/'s regions? | Hunks in sched/'s regions? |
|---|---|---|---|
| p3-mem-thread-pregrow | +691/-201 | none (R34/R48/R60/R88 clean; nearest 7716-7721 = R32) | none in R31/R38/R61/R63/R71; **R62: int-p3c-only** |
| p3-pause-engine | +691/-201 (identical diff) | none | same |
| int-p3c | +1514/-505 | **R48: 16196-16260** (the sample lambda's own tail) | **R62: 19643-19648** (inside pump), **R73: 23413-23418**, **R74: 23850-23952** (tail) |
| p5-conv-identity | +118/-0 (the conv_place lambda + the conv_table/slot_used declarations + its call sites; the wire fields ride wire/schema.toml, not generate.cpp) | none (hunks: 167-172, 16664-16669, 18566-18574, 20816-20822, 21218-21223, 24421-24426, 24474-24479, 24542-24547, 24794-24799) | none |
| p6-kernel-registry | does not touch generate.cpp (24 files: the registry header/cmake/tomls + engines/qfn/CMakeLists.txt:40-45,2225-2230 + metal/CMakeLists.txt:130-136, old-side) | - | - |
| p6-turbo | does not touch generate.cpp nor any engines/qfn file (17 files: serve/, tools/, saguaro.py, docs) | - | - |
| p6-exact-verify | +3/-2 (comment-only, 28648-28655, inside R82) | none | none |

**sample/ (M9) - collision-free regions: R34 (9845-10515), R60 (18873-19481), R88 (7801-7844); colliding: R48
(15901-16272, int-p3c's 16196-16260 hunk lands on the `sample` lambda at the map's 16144 - M9's only R48 piece).
None of the four is movable now** (citations at this base's coordinates - the pre-move file; the move commit's own
lines are cited in section 2):

- **R34** (the head half): `run_head` (9811) launches `strata::core::lm_head`/`lm_head_mix` + `native_head.run`
  (kernel passes); `put_input` (9837) calls `embed_row` + `cudaMemcpyAsync` + `device_sync`; the region's graphs
  (`graphs_stale` 9759, `token_graphs_stale` 10302) call `session_capture`/`session_capture_token` (device capture);
  `res_put` (10210) is a `cudaMemcpy` + `cudaStreamSynchronize`. Device calls throughout - the moved bodies would
  fail the launch-order check's first arm, and the region's lambdas capture a dozen main() locals between them
  (`wt`, `g`, `ss`, `d_logits`, `native_head`, `err`, `d_parts`, `o`, `multi_gpu`, `split_at`, `d_emb`,
  `token_stream`, ...).
- **R48** (the `sample` lambda, 16038): the watchdog thread's sampler - `file_tier_activity`,
  `disk_wait_thread_count`, `progress_now_ms` + a `std::thread` + `std::abort` path; `slot_state` (15983) reads
  `strata::core::session_bytes`/`vmm_available` (device sizing); `mtp_on` (15974) reads `mtp.vram_bytes()` (a
  device query). And int-p3c's hunk sits on it regardless.
- **R60** (the verdicts): `fl_dump_first` (18979) does `vk.copy_logits` (a D2H copy) + `OnDevice`; `fl_verdict`
  (19002) calls `vk.nonfinite_in` + the UNMOVED lambdas `slot_end`/`lane_take_stop`/`slot_turbo`/`adm_first` and
  captures ~12 locals (`bs`, `nan_flush`, `pipe_rows`, `bstat_toks`, `fl_lane_row_ms`, `o`, ...); `pm_verdict`
  (19082, ~230 lines) calls `vk.batch_out`/`commit_deferred` + `cudaEventCreateWithFlags`/`cudaMemcpyAsync` +
  `slot_mtp`'s `prefill`/`draft_launch` (kernel launches) + `stage_verifier`/`fl_verdict`/`learn_round` (unmoved);
  `pm_collect` (19316) polls `mtp_pass_runner`/`draft_poll` (device). Moving any of them verbatim is impossible
  (the callees are not moved; the captures span BSlot/PGroup/Verifier state) and a moved body with those device
  calls fails the check - the same wall p4-unit-2's report struck spec/'s R45/R69 over.
- **R88** (7801-7844 map; 7674-7720 now): `routed_cudaMalloc` for the logits buffer, `mtp.bind`, `native_head`,
  `RemoteExperts::preflight` - device setup, and the `return 1/2` exits are main()'s.

**sched/ (M10) - collision-free regions: R31 (7014-7200), R38 (11922-12196), R61 (19482-19557), R63 (19896-19946),
R71 (22159-22511); colliding: R62 (pump - int-p3c 19643-19648), R73 (int-p3c 23413-23418), R74 (int-p3c
23850-23952).** Movable:

- **R31** - the pure half: `batch_groups_for` (the Options -> `batch_groups::Input` adapter: struct fill + two
  getenv reads + the `strata::program::batch_groups::resolve` call - batch_groups.hpp's own docstring: "Pure (no
  GPU, no environment read)") and `slots_in_windows` (the --batch clamp: arithmetic over `kVerifyMaxT` + the
  adapter, mutating `o.batch` in place and restoring it). No device, no kernel, no clock; the only env reads moved
  with the body, as p4-unit-2's `turbo_repick_on` did. The region's other pieces stay: `slot_drop`/`bslot_ss`
  (device session carves - `OnDevice`/`cudaFree`), the batch_mtp validation block + the clamp block + the
  serve-needs-batch `return 2` (main()'s control flow), `resolve_groups_auto` (see section 2.3 - its latch's
  lifetime blocks a verbatim move).
- R38 (`init_prompt_paths` 11817): `Prefill::init` per stage + `cudaMemGetInfo` (`own_fits` 11857) +
  `OnDevice` - device setup. R61 (`regroup` 19376): `stage_verifier(k).batch_launch_ready` -> `cudaEventQuery`
  (verify.cpp:5062) - device; `group_active`/`end_slots_vram` capture `bs`/`gm`/`GS` and call `slot_end`
  (unmoved). R62 (pump, 19452-19781): the step loop itself - every stage's launch - and int-p3c's hunk. R63
  (`decode_turn` 19790): `pump` + `cudaGetDevice` (`add_main_streams` 19822). R71 (`sync_stages` 22053): device
  stage sync. R73/R74: the read-beat gate + `adm_run` (23496: `cudaGetDevice`, `batch_serve`, threads) - and
  int-p3c's hunks.

So sched/ is the plan's two candidates' only unit with a slice that is collision-free AND device-free AND
self-contained - and R31 is the map's own first anchor of M10's region list ("R31, R38, R61 (regroup), R62 (pump),
R63 (decode_turn), R71, R73, R74"). sample/ is documented above as the lower-collision unit that has nothing to
move - the plan's fallback, as p4-unit-2 ran it for spec/.

### 1.2 Why R31 specifically (the move's own check)

R31's map range (7014-7200 at int-14b; 6891-7077 at this base) carries **zero hunks from all seven branches**
(nearest: the p3 branches' and int-p3c's 7716-7721, R32's slot-budget head; p5-conv-identity's hunks all sit at
16664+; p6-exact-verify's at 28648), and no branch adds, removes or edits a `batch_groups`/`slots_in_windows`/
`batch_groups_for` name (tree-wide grep: the only references anywhere are generate.cpp's own - no serve/tools/test
pin names them; `serve/env_switches.py` and `tools/test_repeatable_switches.py` name the two env switches only as
classification entries, section 3). The two lambdas are mutually dependent (`slots_in_windows` calls
`batch_groups_for`) and land together; `resolve_groups_auto` (the third caller) stays - section 2.3.

## 2. What moved (the move commit `b896b976b7`)

| What | From (this base) | To | Lines |
|---|---|---|---|
| `batch_groups_for` (R31 - the Options -> Input adapter, its two env reads inside) | generate.cpp's main(), 6891-6906 | `engines/qfn/src/sched/group_policy.cpp` + `include/strata/sched/group_policy.hpp`, as `strata::sched::batch_groups_for(const GroupPolicy&, bool)` | 16 |
| `slots_in_windows` (R31 - the --batch clamp) + its 4-line doc comment | generate.cpp, 6937-6953 | same, `strata::sched::slots_in_windows(const GroupPolicy&, int)` | 17 |
| `GroupPolicy` - the explicit state struct the two lambdas' `[&]` captures became | new (the captures were implicit) | the header; built in main() at 6904-6905 (comment 6900-6903: after the batch_mtp resolution, before its first call site 6913) | +6 in generate.cpp |
| generate.cpp | - | `#include "strata/sched/group_policy.hpp"` + the 33 moved lines deleted (16 + 17 with the comment) + the struct (+6) + 5 reference lines rewritten qualified (`strata::sched::`), arguments and positions unchanged | +12/-38 |
| `engines/qfn/CMakeLists.txt` | - | new `strata_sched` STATIC library (CPU-only, beside `strata_spec`/`strata_turbo`) + the `strata` target's link list gains it + the `strata_sched` -> `${_strata_gpu_runtime_target}` link (section 2.4) + new `group_policy_test` target + ctest name | +21/-1 |
| `engines/qfn/metal/CMakeLists.txt` | - | the Metal host-source list (which compiles the same generate.cpp) gains `sched/group_policy.cpp` beside the other moved sources | +1 |
| `engines/qfn/src/sched/group_policy_test.cpp` | new | the unit test (CPU only; 16 check arms compiled on this build - the source carries 17: the `#if !defined(SAGUARO_USE_HIP)` nv block's two checks vs the HIP build's single-check guard arm) | +163 |

generate.cpp: 31,304 -> 31,278 lines. The namespace is `strata::sched` - the tree's convention (p4-unit-1's
`strata::spec`, p4-unit-2's `strata::turbo`); a rename to whatever ARCH names the unit is a change, flagged not
made (open question 1).

### 2.1 Verbatim: the mechanical check and every disclosed rewrite

The two bodies were diffed mechanically: the pre-move file (`scratch/p4/base_generate.cpp`) plus exactly the
disclosed rewrites below, re-indented -4 (main()'s 8-space lambda body -> the namespace's 4-space free function),
equals the new file's bodies byte-for-byte (`scratch/p4/expect_bgf.txt`/`expect_siw.txt` vs `actual_bgf.txt`/
`actual_siw.txt`, both diffs clean). The disclosed rewrites - the capture reads going through the state struct,
the plan's own "(explicit state struct for the captured locals)":

- `batch_groups_for`: signature `auto batch_groups_for = [&](bool mtp_on)` ->
  `strata::program::batch_groups::Result batch_groups_for(const GroupPolicy& st, bool mtp_on)` (the return type
  was deduced from `resolve`'s); `o.batch_groups_set`/`o.batch_groups_auto`/`o.batch_groups`/`o.batch` ->
  `st.`-prefixed (4 reads); `o.adapt_async` -> `st.adapt_async`; `(int) stages.size()` -> `st.later_stages`
  (read once at construction - `stages` has no mutator after 5717's `push_back`: no resize/clear/erase/assign
  between the construction point and the last call site 7204, verified by grep - so the per-call read and the
  once-read are the same value); `piped_mtp_env` -> `st.piped_mtp`. The two `getenv` reads (with the
  `#if !defined(SAGUARO_USE_HIP)` guard and its comment) and the `resolve` call: unchanged.
- `slots_in_windows`: signature likewise; `batch_mtp` -> `st.batch_mtp` (2 reads, one inside the call below);
  `o.batch` -> `st.batch` (3: the asked read, the in-loop set, the restore); `batch_groups_for(batch_mtp)` ->
  `batch_groups_for(st, st.batch_mtp)`; `!stages.empty()` -> `st.later_stages > 0` (equivalent: `later_stages`
  IS `(int) stages.size()`, >= 0); `cap * ((int) stages.size() + 1)` -> `cap * (st.later_stages + 1)`. The 4-line
  doc comment moved byte-identical (its "resolved below" now reads across the include - kept verbatim, flagged as
  a next-cleanup nit, p4-unit-2's N2 precedent).

`st.batch` is written through a reference member (`int& batch`) - the same mutation the lambda made to `o.batch`
(set in the loop, restored after); the test pins the restore. `st.batch_mtp` is a `const bool&` to main()'s
resolved local: the validation block's later `batch_mtp = false` (6925) is seen through the reference exactly as
the capture saw it.

### 2.2 The state struct, and why it carries references

`Options` (generate.cpp:672) and the `stages` vector (`vector<unique_ptr<GpuStage>>`, `GpuStage` generate.cpp's
file-scope struct) are **generate.cpp file-local types** - a library TU cannot name them. The map's section 4
names `Options o` and `GpuStage` as the structs a move must own or split (both are M1/M11+ work, and M1 collides
with every branch per p4-unit-2's re-rating), so `GroupPolicy` carries the seven fields the moved bodies touch:
five `Options` fields by reference (`bool& batch_groups_set`, `bool& batch_groups_auto`, `int& batch_groups`,
`int& batch`, `int& adapt_async`), `int later_stages` + `bool piped_mtp` by value (the once-reads), and
`const bool& batch_mtp`. Built in main() as an aggregate from the same locals, in the order the captures
declared them; the references see every later mutation, as the `[&]` capture did. When M1 (config/) lands, the
struct's reference members become `config::Settings` reads - a change for that wave, not this move.

### 2.3 What stayed, and why (the moves-only rule)

- `resolve_groups_auto` (6975-6992, the third `batch_groups_for` caller): its call is now qualified
  (`strata::sched::batch_groups_for(group_policy, batch_mtp)`), but the lambda itself stays: its `groups_said`
  latch is declared at 6974 - AFTER the point `GroupPolicy` must be constructed (the validation block calls
  `batch_groups_for` at 6913) - so a reference member to it would dangle at construction; moving it would need
  either a re-declaration of a main() local (a change beyond the move) or a pointer member (a rewrite beyond the
  capture reads). Flagged as M10's next slice with the lifetime answer (open question 2).
- The batch_mtp validation block (6906-6927), the clamp block (6953-6960), the serve-needs-batch `return 2`
  (6962-6969), `slot_drop`/`bslot_ss` (device session carves), the Mac clamp: unchanged (control flow / device).
- The two `getenv` reads moved WITH the body (same reads, same per-call timing) - as p4-unit-2's
  `SAGUARO_ROUTE_PRIOR`/`RESIDENT` did. No other env read moved; no new one exists (the env-ban surface is
  unchanged: same names, same sites, one file apart).

### 2.4 The SAGUARO_USE_HIP consistency (the one build-side subtlety)

The moved body keeps generate.cpp's `#if !defined(SAGUARO_USE_HIP)` line verbatim (the
`SAGUARO_BATCH_GROUPS_NV_SERIAL` read). That define is NOT a global compile definition: it rides
`strata_hip_runtime`'s INTERFACE (`engines/qfn/cmake/hip_backend.cmake:106`), so targets see it only by linking
the GPU runtime target - `strata` (generate.cpp) links `${_strata_gpu_runtime_target}`. A CPU-only
`strata_sched` would compile WITHOUT the define on the HIP arm and silently include the nv line generate.cpp
excludes - a behaviour change on two-card HIP splits (`resolve`'s `TwoCardsSerialFaster` arm). So `strata_sched`
links `${_strata_gpu_runtime_target}` when set (`if(DEFINED ...)`, CPU-only builds skip it), and
`group_policy_test` links it too (so the test TU's guard view matches the library's in every config). The
invariant is by construction: group_policy.cpp sees exactly the SAGUARO_USE_HIP generate.cpp sees - CUDA
(never defined -> nv read in), HIP (defined -> out), the gfx906-HIP-compat arm (the `CUDA::cudart` shim, as
strata links it -> same view either way), CPU-only (undefined, as generate.cpp would be), Metal (the host list
compiles it with Metal's definitions - undefined -> in, as generate.cpp's own guard says). The HIP arm's build
is the manager's to confirm (section 5).

No behaviour change: same code, same call order; no moved body touches a device, a kernel or a clock (section
4); G0's premise holds: no compile flag changed anywhere (the CMake diff adds one CPU library + one test target +
link entries - no kernel TU's inputs changed), so the kernel targets are byte-identical inputs. No locks, no
threads, no stdout added (the moved bodies contain no printf at all; `resolve_groups_auto`'s stayed put).

## 3. Tests run and their results (CPU only, one at a time)

| What | Command | Result |
|---|---|---|
| baseline configure + build (pre-move) | `cmake -S engines/qfn -B scratch/build-qfn-base -G Ninja -DSAGUARO_BUILD_TESTS=ON` (CUDA off - no nvcc/hipcc on this host) + `cmake --build` | configure rc 0; full build rc 0 (321/321 steps, zero warnings) |
| baseline ctest (pre-move) | `ctest --test-dir scratch/build-qfn-base -j4` | **128/130** - the 2 failures are this host's known env pair: pool_tasks_test (180 s timeout), pool_cores_test; 4 GPU-gated skips (expert_multi_test, native_hadamard_test, tq_cpu_parity, tq_cpu_parity_avx2); platform_numa_test passed |
| generate.cpp syntax check (pre-move) | `g++ -std=c++20 -fsyntax-only -DSTRATA_VERSION='"1.3.10"' -I scratch/p4/stub -I engines/qfn/include -I engines/qfn/metal/include -I runtime/mem/include engines/qfn/src/program/generate.cpp` | **rc 0, zero output** (the stub: a copy of `engines/qfn/metal/include/metal_compat/cuda_runtime.h` - the header the tree's own Metal build compiles generate.cpp with - plus the `CUDART_VERSION 12060` define the fake stub carries; p4-unit-1/2's method) |
| post-move build (fresh, full) | `cmake -S engines/qfn -B scratch/build-qfn-new ... -DSAGUARO_BUILD_TESTS=ON` + `cmake --build` | rc 0 (325/325 steps; group_policy.cpp + group_policy_test compile clean, zero warnings) |
| the new unit test | `./scratch/build-qfn-new/group_policy_test` | **OK, rc 0** (16 arms: the default resolution; SAGUARO_BATCH_MTP_SERIAL=1 -> BatchMtp/1 group and unset -> piped/2 groups + mtp_dropped (the env read that moved, both arms, set/unset in-process); the mtp_on parameter vs the state's flag; adapt_async -> AdaptAsync; SAGUARO_BATCH_GROUPS_NV_SERIAL unset/0 -> TwoCardsSerialFaster/pipelined (this build; the HIP build's single-check arm pins the guard excluding the read); slots_in_windows: n <= cap as asked, --batch-mtp as asked, no-split clamp 16->8, split 2-groups-holds 16, split walks 13->12 (auto_groups(2,12)=3), and st.batch restored both clamp arms) |
| post-move ctest (fresh build dir) | `ctest --test-dir scratch/build-qfn-new -j4` | **129/131** - group_policy_test OK (#52), batch_groups_test OK (#85, the library the moved code calls - the pure `resolve` the adapter feeds), registry_test/draft_glue_test OK; the failures are the baseline's env pair one for one; 4 GPU-gated skips |
| post-move ctest (incremental dir) | reconfigure + `cmake --build scratch/build-qfn-base` + `ctest ... -j4` | build rc 0 (4 steps - the new targets only; the `strata` target does not exist in a CPU-only build, generate.cpp is not compiled there); ctest **129/131** - the same set |
| generate.cpp syntax check (post-move) | the same command | **rc 0, zero output** (the edited 31K-line TU compiles clean) |
| verbatim check | the mechanical diff of section 2.1 (`scratch/p4/expect_*.txt` vs `actual_*.txt`) | clean - both bodies byte-identical modulo the disclosed rewrites |
| source-text pins | `grep -rln` of the moved names + the two env names over `serve/ tools/ tests/ engines/qfn/tests/ runtime/` | **no pin on the moved names**; the two env names appear only as classification entries: `serve/env_switches.py:50,52` (the server's static list) and `tools/test_repeatable_switches.py:49,140` (the REVIEW list) - that tool's `switch_reads()` walks `engines/qfn/src` RECURSIVELY and its assertions are membership-only (not file attribution), so the two relocated reads stay found; checked by hand, the module is not among the plan's named ones and was NOT run (p4-unit-2's precedent) |

No other test modules were run (the plan names the build, ctest and the launch-order check; nothing outside
engines/qfn changed). The five generated-file checks are not owed: no generated file (wire codecs etc.) is
touched. `serve/qfn_engine.py`: 0-line diff - `tools/saguaro/extract_qfn_engine.py` is not owed.

## 4. The launch-order check the plan asks for

**No launch-trace test exists in this tree** (re-verified as p4-unit-1/2 did: `grep -rl
'launch.trace\|launch.order\|kernel.order'` over `tests/`, `engines/qfn/tests/`, `serve/`, `tools/` - 0 matches).
What was checked instead, for "no kernel launch order changes" - p4-unit-1's three arms:

1. The moved bodies contain no kernel launch, no CUDA call and no device interaction at all (read + the mechanical
   diff - section 2.1): `batch_groups_for` is a struct fill + two getenv reads + `batch_groups::resolve` (the
   header's own docstring: "Pure (no GPU, no environment read): generate.cpp passes in what it knows");
   `slots_in_windows` is arithmetic over `kVerifyMaxT` + the adapter + the in-place clamp/restore. Zero cuda names
   in either file (grep: the only hits are comments and the one `#if !defined(SAGUARO_USE_HIP)` guard). They
   cannot reorder a launch.
2. The 5 reference lines are the same statements in the same positions with the same arguments - only the callee's
   qualification changed and the state struct rides along as the new first argument; the diff was reviewed hunk by
   hunk (`git show b896b976b7`, generate.cpp +12/-38: +1 include, +6 the struct, 5 lines rewritten (-5/+5), -33
   the two lambdas + the comment - nothing else).
3. No compile flag, kernel source, or kernel-target input changed (the CMake diff, section 2): every kernel TU's
   inputs are byte-identical, which is G0's own criterion - the card-side G0 confirmation is the manager's
   (section 5). The one build-side addition (section 2.4's runtime-target link) adds a usage requirement, not a
   flag to any kernel TU.

## 5. GPU work owed to the manager (listed, not run)

1. The `strata` target's real builds with the moved file: CUDA (nvcc), HIP (hipcc - **the arm that exercises
   section 2.4's `strata_sched` -> `strata_hip_runtime` link and the guard's exclusion**), Metal (macOS - the
   metal/CMakeLists.txt list change is compile-unverified here: no macOS on this host; `group_policy.cpp` carries
   zero cuda names, so it compiles under any backend, but that is unverified), the gfx906-HIP-compat arm (the
   `CUDA::cudart` shim link - same view as strata by construction, unexercised), Windows clang-cl (P4 item 2's
   rule for the new unit - `group_policy.cpp` is plain C++20, no intrinsics; the test's env helpers use
   `arch_defaults_test.cpp`'s `_WIN32`-guarded `_putenv_s`/`setenv` pair).
2. G0 (build-identical: `.text`/`.rodata` + kernel list equal) on the CUDA and HIP arms - the plan's per-commit
   gate for a flags-unchanged move (the host TU's output changes by construction, as any move's does; the kernel
   list and every flag are unchanged); G1 is not owed (no behaviour path changed) unless the manager wants the
   belt-and-braces run.
3. The pre-existing host-env failures (pool_tasks_test timeout, pool_cores_test; platform_numa_test's documented
   load-flakiness) are this container's NUMA/CPU-pool environment, shown pre-move; a card host should see them
   green or not at all.

## 6. Conflicts expected with each active branch

Three-way merges simulated with `git merge-file` (base = the branch's merge-base file, ours = post-move HEAD,
theirs = the branch tip; logs under `scratch/p4/merge/`):

| Branch | File | Merge | Detail |
|---|---|---|---|
| p3-mem-thread-pregrow | generate.cpp | **clean (rc 0)** | zero hunks in R31's range (nearest 7716-7721, R32); anchors shift, no overlap |
| p3-pause-engine | generate.cpp | **clean (rc 0)** | identical generate.cpp diff to the above |
| int-p3c | generate.cpp | **clean (rc 0)** | its hunks (13041-13069, 15699-16260, 16610-19648, 21573, 23413-24754, 26303-29739 old-side) all sit outside R31's 7014-7200 |
| p5-conv-identity | generate.cpp | **clean (rc 0)** | its 9 hunks (167-172 ... 24794-24799) all sit outside R31's range; its include hunk (167-172) is 130+ lines from this move's (line 34) |
| p6-exact-verify | generate.cpp | **clean (rc 0)** | comment-only at 28648-28655 (R82) |
| p6-kernel-registry | engines/qfn/CMakeLists.txt | **clean (rc 0)** | its hunks (40-45, 2225-2230 old-side) vs this move's (1270, 2081-2092, 2148-2155) - no overlap |
| p6-kernel-registry | engines/qfn/metal/CMakeLists.txt | **CONFLICT (rc 1), trivial** | ONE conflict, and NOT on this move's line: ours' p3-binding-probe lines (the `binding_selftest.cpp` source + its comment on `add_library(strata_metal_host ...)`, landed between `3a4977c09b` and this branch) vs theirs' `target_include_directories` change (+ `${SAGUARO_ROOT}/../../include` + the arch_rows comment) on the adjacent line - resolution: keep both sides. This move's own `${S}/sched/group_policy.cpp` host-list line merged clean (it sits above the conflict, inside the source list) |
| p5-conv-identity | engines/qfn/CMakeLists.txt | **clean (rc 0)** | its conv_identity_test seat (2324-2335) vs this move's blocks |
| p6-turbo | (none) | no possible conflict | touches no file this move touched (serve/, tools/, saguaro.py, docs) |

One carry for whoever merges p5-conv-identity (the p4-unit-2 review's N1, unrelated to this move): its `conv_place`
lambda carries UNQUALIFIED `Turbo tb;` (its base :20867) and `turbo_key(tb, key, val);` (:20882) - the merged tree
does not compile until those two lines are qualified (`strata::turbo::`, p4-unit-2's move); this move does not
touch those lines (they sit ~14,000 lines below R31's range) and the generate.cpp merge above is textually clean.
One note for whoever merges the split-map branch (`saguaro/q1-p4-split-map`, still not in this base's history):
its line ranges are at int-14b; this move shrinks generate.cpp by -26 lines net from the moved block on (31,304 ->
31,278) - its anchors re-find fine (the tool), but the map's R31 row is now half-spent (the pure half has a home;
`slot_drop`/`bslot_ss`/`resolve_groups_auto` remain).

## 7. Open questions

1. **The namespace:** `strata::sched` follows the tree's convention (p4-unit-1's `strata::spec`, p4-unit-2's
   `strata::turbo`); ARCH's target naming for the unit (ARCH 8's sched/ = Scheduler: ranks, admission, StepPolicy,
   ReadPipeline) is the target state - a rename is a change, flagged not made.
2. **`resolve_groups_auto` is M10's next slice, with a lifetime answer needed:** its `groups_said` latch is
   declared after the point `GroupPolicy` must exist (section 2.3). Moving it needs either the latch hoisted to
   the struct's construction point (a change to main()'s declaration order) or a pointer member - the manager's
   call; R38/R61/R62/R63/R71/R73/R74 all need the map's section-4 state-struct design (BSlot/PGroup/Verifier
   splits) before a verbatim move is possible.
3. **The moved comment's "resolved below"** now reads across the include (kept byte-identical - the verbatim
   standard outranks the stale pointer; a next-cleanup nit, p4-unit-2's N2 precedent).
4. **The split-map branch is still not in this branch's history.** The map was read via `git show` (copy at
   `scratch/p4/P4-SPLIT-MAP.md`, untracked) and `ref/P3-JOBS.md` is absent from this tree and its history. The
   manager may want that branch merged first so the next P4 unit re-finds anchors with `tools/gen_region_map.py`
   (run here from `scratch/p4/` against the current file - its output at `scratch/p4/regions_current.txt`) instead
   of by hand.
5. **The next unit is the manager's call.** Left of M10: its device-entangled regions (section 1.1's list - each
   needs the state-struct design); sample/ (M9) stays blocked until the Verifier/BSlot splits land; wave 1's
   re-rating since p4-unit-2: M2 (platform/) is now collision-free against the active list (foreign-pressure left
   it - the map's R18/R20 P3 column named it; R19's disk/IO probes are the clean CPU slice p4-unit-2 noted), M3
   (obs/) stays five multi-unit halves, M5 (gpu/) stays R26-tail-collided. Not decided here.
6. **The report is committed against the plan's "untracked" note** - the run instruction's ("write it and commit
   it") and the house precedent's (REPORT-p4-unit-1.md, REPORT-p4-unit-2.md, both force-added past the shared
   `info/exclude` that names them - line 1761 here, via git's own `check-ignore` resolution); the tracking status
   is the only deviation.

## 8. Rules checked / constraints honoured

- **No GPU:** no CUDA/HIP build or test binary, no engine, no `nvidia-smi`. CPU only; the metal_compat stub method
  for the syntax check (the tree's own compile gate for generate.cpp).
- **Worktree containment:** every path relative; nothing outside the worktree read, listed or written (the one
  outside path shown came from git's own `git check-ignore -v` resolution of REPORT-p4-unit-3.md - the house
  precedent's); scratch files under `scratch/p4/` (the stub, the base copy, the expect/actual diffs, the merge
  simulations, the logs, the map + tool copies); no `cd`, no `git stash`, no `pkill -f`/`pgrep -f`.
- **Commits:** one per step (`b896b976b7` the move; this report to follow), `git add` of the named files only,
  never `git add -A`; no Co-Authored-By / Claude-Session / Assisted-by lines.
- **`serve/qfn_engine.py` untouched** (0-line diff), so `tools/saguaro/extract_qfn_engine.py` is not owed.
- **No sub-agents; no questions asked** (unattended); decided and carried through every step of the plan.
- The plan's named tests only, one at a time (section 3); no test weakened (group_policy_test is additive; the
  ctest suite grew by one, 130 -> 131; nothing answered -> refused).