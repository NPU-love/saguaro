# REPORT-p4-unit-2 - P4 item 1, second step: spec/ has no movable region left - the map's next lowest-collision unit, turbo/ (M4), moved (moves only)

PLAN-p4-unit-2. Base: p4-unit-1's reviewed tip `3794f0661c` (int-14c `3e8b7b5176` + the move `361cebfd63` + its report
+ the review; generate.cpp 31,397 lines at this base - int-14c's 31,429 minus p4-unit-1's net -32). Host: this
worktree. **CPU only - no GPU, no engine run, no nvidia-smi.** One move commit (`8b068d1acd`); no cleanup commit was
needed (the move forced none - every moved piece is a free function or a file-scope global, nothing captured).

## 1. The unit, and why (the plan's per-branch check)

**The plan's primary target - the next spec/ region - has nothing left that is movable. The unit moved is turbo/
(the map's M4), its whole remaining generate.cpp slice: region R12.**

### 1.1 Why spec/ is spent (the plan's fallback condition)

The remaining M8 regions (R04/R11 moved with p4-unit-1; R60's verdicts are M9 sample/'s per the map's own row) are:
R40 (the MTP setup), R45 (prompt_draft_kv), R69 (the draft lambda), R84 (draft_next), R91 (the lookahead half).
Checked against the seven named branches (section 1.2) and against movability:

- **R45 / R84 / R91 carry zero branch hunks** (collision-free in the plan's sense) **but none is movable now:**
  all are CUDA-coupled - their bodies need the drafter/verifier/prefill types whose headers pull `<cuda_runtime.h>`
  (`strata/core/mtp.hpp:29` includes it directly; prefill.hpp -> session.hpp the same) - so none can join a CPU-only
  library TU (the strata_spec convention p4-unit-1 set; this unit's strata_turbo follows it), and none passes the
  launch-order check p4-unit-1 used (a moved body with no device interaction): prompt_draft_kv calls
  `Prefill::draft_kv` (a kernel pass),
  draft_next calls `df2.draft`/`mtp.draft`/`dm.draft`/`ver.tap_dev()`/`prefetch_rows`, R91's setup does the router
  `cudaMemcpy`. R45 and R69 also carry the map's explicit M7 note ("the draft K/V (R45) and the draft-of (R69) touch
  the slot state - coordinate with M7's BSlot split"); R84's deferral was upheld by the review (`3794f0661c` N1: the
  "slated to DELETE" claim struck - draft_next is live code in the main context's spec loop - but "the deferral itself
  still stands on M8's M7 dependency + the moves-only rule"); R91's RouterLookahead is a file-tier page warmer, not a
  token drafter (the review verified and agreed; M13 also claims R91's hit-path half). p4-unit-1 deferred exactly
  these with exactly these reasons; the review accepted every one.
- **R40** (the MTP block, generate.cpp 12688-12768 at this base): no branch hunk touches it, but it is an ~80-line
  inline device-setup block (cudaMalloc / OnDevice guards / bind / prepare_rounds) capturing ~20 main() locals, it
  reads `bslot_ss` (`mtp_pass_runner.setup(..., *bslot_ss.back()[0], ...)` - M7's slot state), and the map's R40
  range tail (the rp_stage machine's declarations, now 12938-12960) is rewritten by p3-foreign-pressure and
  int-p3c (their hunks at int-14b 13041). Not a verbatim slice.
- **R69's draft lambda** (21480-21483, 4 lines): reads `slot_mtp[b]->kv_state()` and `mtp.kv_state()` - slot state,
  the map's explicit M7 note; and R69's range carries every p3 branch's hunk at int-14b 21573 (the slot_restore tail,
  the return-after-give counter).
- **R60's verdicts** (fl_dump_first/fl_verdict/pm_verdict/pm_collect): the map's M9 (sample/) owns them (ARCH 8 puts
  Verify in sample/) - not this unit's spec/.

So spec/ has nothing left that is collision-free AND movable: the plan's fallback applies - "take the next unit the
map rates lowest-collision instead and say why".

### 1.2 The per-branch check (the plan's seven branches, run as p4-unit-1 ran it)

`git diff $(git merge-base HEAD saguaro/q1-<b>) saguaro/q1-<b> -- engines/qfn/src/program/generate.cpp`:

| Branch | generate.cpp diff vs merge-base | Hunks in R12's range? | Added/deleted turbo names? |
|---|---|---|---|
| p3-memory-modes | +878/-197 | none | none (context lines only) |
| p3-foreign-pressure | +1067/-497 | none | none |
| p3-pause-engine | +691/-201 | none | none |
| p3-mem-thread-pregrow | +691/-201 | none | none |
| p5-conv-identity | (does not touch generate.cpp) | - | - |
| int-p3c | +1514/-505 (the p3 jobs integrated; adds the StdinShared hunks) | none | none |
| int-p5b | +25/-0 (the BSlot/AdmReq/serve-loop rank fields) | none | none |

R12's range is generate.cpp 1493-1585 at this base (the map's 1527-1616 at int-14b). Not one branch has a hunk
inside it, and not one adds, removes or edits a turbo name - every turbo-name line in the branch diffs is pure
context (verified per branch: `grep '^[+-].*\bTurbo\b\|^[+-].*turbo_\|^[+-].*g_turbo'` over each diff: 0 lines).

### 1.3 Why turbo/ (M4) is the map's next lowest-collision unit

The map's wave 1 rates M1-M5 "leaves, no P3 collision". Re-rated against the seven live branches (direct check +
the map's P3 column):

- **M1 (config/)** - no longer collision-free: every p3 branch + int-p3c has hunks at int-14b 335 (R05's env
  readers), 1043 (R85's `Options`) and 1299 (R10's `usage`) - the regions each branch extends with its own knobs.
- **M2 (platform/)** - R18's map P3 column names foreign-pressure (p4-unit-1's table also attributed "R18/R20
  pressure globals" to that job), and R25/R86 are device-coupled (the PCIe probes, the warm thread, the NUMA/
  stage-weight trim) - they fail the launch-order check. R19 alone is CPU-only, but the unit is partial.
- **M3 (obs/)** - the map's column is clean, but its row is five surgical "halves" out of multi-unit regions
  (R08+exec, R21+experts, R34+model/experts, R52+sched/serve, R90+mem/conv) - extraction judgement, not a verbatim
  move.
- **M5 (gpu/)** - every branch has a hunk at R26's tail (int-14b 3285, the new load-plan helpers after
  `saguaro_fatal_trace`), and the map's column flags R26 (unloaded-wait).
- **M4 (turbo/)** - the map's P3 column is "-" for R12; one unit, one contiguous block (1493-1585), and it lands
  WHOLE: R11 moved with p4-unit-1 and R12 is all that is left of M4's row ("R12, R11 (chain_tail/extra_sources are
  spec - see M8), the g_turbo_* globals"). Pure CPU: a string parse, two getenv reads, the stdio refusals and the
  atomics are the whole of it - no device, kernel or clock touch, so the launch-order check holds trivially, and the
  unit test runs on the CPU alone. Zero hunks and zero turbo-name edits across all seven branches (section 1.2).

The map's M4 note is honoured: "the g_turbo_skip_live fold stays with experts/ until M12" - `fold_skip_usage` stays
in generate.cpp; only its references to the moved globals are qualified.

## 2. What moved (the move commit `8b068d1acd`)

| What | From (this base) | To | Lines |
|---|---|---|---|
| `Turbo` struct + `off()` (R12) | generate.cpp's anonymous namespace, 1497-1501 | `engines/qfn/include/strata/turbo/registry.hpp`, as `strata::turbo::Turbo` | 5 |
| `turbo_key` / `turbo_repick_on` / `turbo_drop_of` / `turbo_skip_of` (R12) | generate.cpp, 1502-1531, 1549-1585 | `engines/qfn/src/turbo/registry.cpp`, `strata::turbo::` | 4 bodies |
| `g_turbo_res` / `g_turbo_ssd` / `g_turbo_skip_live` / `g_turbo_skip_dirty` (R12) | generate.cpp, 1533-1545 | extern in the header, defined in the .cpp | 4 globals |
| generate.cpp | - | `#include "strata/turbo/registry.hpp"` + the 94-line block deleted + 26 reference lines rewritten qualified (`strata::turbo::`), arguments and positions unchanged | +27/-120 |
| `engines/qfn/CMakeLists.txt` | - | new `strata_turbo` STATIC library (CPU-only, beside `strata_spec`); the `strata` target's link list gains it; new `registry_test` target + ctest name | +11/-1 |
| `engines/qfn/metal/CMakeLists.txt` | - | the Metal host-source list (which compiles the same generate.cpp) gains `turbo/registry.cpp` beside the other moved sources | +1 |
| `engines/qfn/src/turbo/registry_test.cpp` | new | the unit test (CPU only) | +100 |

**Verbatim:** the four bodies and the four global definitions diffed against the pre-move generate.cpp
(`scratch/p4/base_generate.cpp`) - byte-identical, both parts' diffs clean (`scratch/p4/base_bodies_*.txt` vs
`scratch/p4/new_bodies_*.txt`). No state struct was needed: every moved piece is a free function or a file-scope
global - the R12 slice captured nothing (the anonymous-namespace free functions and globals; the capturing spec
lambdas that DO remain in generate.cpp are the M7-blocked ones of section 1.1). No cleanup commit was needed.

The namespace is `strata::turbo` - the tree's convention (every unit lives under `strata::`; p4-unit-1's was
`strata::spec`); ARCH 8.1's `saguaro::turbo` is the target state, a rename for whenever the unit completes (open
question 4). The new library has no link dependency: `strata/program/turbo_skip.hpp` and `strata/program/
repeatable.hpp` are header-only (all inline), so `strata_turbo` is a plain STATIC library with `include` on its
path - the same shape as `strata_spec`.

No behaviour change: same code, same call order; no moved body touches a device, a kernel, an env beyond the two
reads that moved with `turbo_repick_on`, or a clock (section 4). G0's premise holds: no compile flag changed
anywhere (the CMake diff adds one CPU library + one test target + one link entry), so the kernel targets are
byte-identical inputs. The moved functions' `static` latches (`said`, `repick`) keep one instance per program
exactly as before (the anonymous-namespace statics were per-TU; the library is linked once).

## 3. Tests run and their results (CPU only, one at a time)

| What | Command | Result |
|---|---|---|
| baseline configure + build (pre-move) | `cmake -S engines/qfn -B scratch/build-qfn-base -G Ninja -DSAGUARO_BUILD_TESTS=ON` (CUDA off - no nvcc on this host) + `cmake --build` | configure rc 0; full build rc 0 (247 steps). Note: the suite's default is OFF in this published tree (`tests/CMakeLists.txt` is absent - "the published source leaves out" it), so the flag is explicit; the 129 tests register from engines/qfn/CMakeLists.txt itself |
| baseline ctest (pre-move) | `ctest --test-dir scratch/build-qfn-base -j4` | **127/129** - the 2 failures are this host's known env pair: pool_tasks_test (180 s timeout), pool_cores_test; platform_numa_test passed under -j4 (4 skips: the GPU-gated expert/hadamard/tq tests) |
| generate.cpp syntax check (pre-move) | `g++ -std=c++20 -fsyntax-only -DSTRATA_VERSION='"1.3.10"' -I scratch/p4/stub -I engines/qfn/include -I engines/qfn/metal/include -I runtime/mem/include engines/qfn/src/program/generate.cpp` | **rc 0, zero output** - the stub is a copy of `engines/qfn/metal/include/metal_compat/cuda_runtime.h` (the header the tree's OWN Metal build compiles generate.cpp with - metal/CMakeLists.txt:160) plus the `CUDART_VERSION 12060` define the fake stub `src/gpu/fake/compat/cuda_runtime.h` carries; `strata/gpu/runtime.hpp` comes from metal/include on the path |
| the new unit test | `./scratch/build-qfn-base/registry_test` | **OK, rc 0** (Turbo::off's arms; turbo_key's clamp + wire + unrelated-key; turbo_repick_on's default arm; turbo_drop_of exact + under --repeatable; turbo_skip_of's refusal order - repeatable, residency table, ssd layout, bar_of; the four globals' round-trip) |
| post-move build (fresh, full) | `cmake -S engines/qfn -B scratch/build-qfn-new -G Ninja -DSAGUARO_BUILD_TESTS=ON` + `cmake --build` | rc 0 (321/321 steps; registry.cpp + registry_test compile clean, no warnings) |
| post-move ctest (fresh build dir) | `ctest --test-dir scratch/build-qfn-new -j4` | **128/130** - registry_test OK, draft_glue_test OK; the failures are the baseline's env pair one for one; platform_numa_test passed |
| post-move ctest (incremental dir) | `ctest --test-dir scratch/build-qfn-base -j4` | **127/130** - the same set plus platform_numa_test flaking under -j4; it passes alone (rc 0, "numa_test: ok") - the documented load-flake, same env cause as p4-unit-1 recorded |
| generate.cpp syntax check (post-move) | the same command | **rc 0, zero output** (the edited 31K-line TU compiles clean) |
| verbatim check | `diff` of each moved body against `scratch/p4/base_generate.cpp` | clean - byte-identical (section 2) |
| source-text pins | `grep -rln` of the moved names + the four refusal messages over `serve/ tools/ tests/ engines/qfn/tests/` | **no pin**: the serve/ "turbo_key" hits are the Python `turbo_keys` (serve/turbo_live.py:53 - a different function); `tools/test_repeatable_switches.py` names turbo_repick_on only in a descriptive REVIEW note; `engines/qfn/tests/program/turbo_skip_map_test.cpp` mentions the names only in comments (and it includes only the header-only turbo_skip.hpp - it passed in ctest, #20) |

`tools/test_repeatable_switches.py` is not among the plan's named modules and was NOT run; it was checked by hand
because the move relocates two getenv reads: its `switch_reads()` walks `engines/qfn/src` recursively (line 773),
the reads now live in `src/turbo/registry.cpp` - still under SRC - and SAGUARO_ROUTE_PRIOR / SAGUARO_ROUTE_RESIDENT
are still in its REVIEW list; its assertions are membership-only (not file attribution), so it passes unchanged.
No other test modules were run (the plan names the build, ctest and the launch-order check; nothing outside
engines/qfn changed). The five generated-file checks are not owed: no generated file (wire codecs etc.) is touched.

## 4. The launch-order check the plan asks for

**No launch-trace test exists in this tree** (re-verified as p4-unit-1 did: `grep -rl 'launch.trace\|launch.order\|
kernel.order'` over `tests/`, `engines/qfn/tests/`, `serve/`, `tools/` - 0 matches). What was checked instead, for
"no kernel launch order changes":

1. The moved bodies contain no kernel launch, no CUDA call and no device interaction at all (read and diffed -
   section 2): `turbo_key` is a string compare + clamp/atoi/wire_of; `turbo_repick_on` reads two envs and the
   repeatable flag; `turbo_drop_of`/`turbo_skip_of` are the repeatable/repick/residency checks + the stdio refusals +
   `turbo_skip`'s pure functions; the globals are a bool, an int and two atomics. They cannot reorder a launch.
2. The 26 reference lines are the same statements in the same positions with the same arguments - only the callee's
   (or the global's) qualification changed; the diff was reviewed hunk by hunk (`scratch/p4/move.diff`: +1 include,
   -94 the block, 26 qualified lines - nothing else).
3. No compile flag, kernel source, or kernel-target input changed (the CMake diff, section 2): every kernel TU's
   inputs are byte-identical, which is G0's own criterion - the card-side G0/G1 confirmation is the manager's
   (section 5).

## 5. GPU work owed to the manager (listed, not run)

1. The `strata` target's real builds with the moved file: CUDA (nvcc), HIP (hipcc), Metal (macOS - the
   metal/CMakeLists.txt list change is compile-unverified here: no macOS on this host; `registry.cpp` carries zero
   cuda names - no `<cuda_runtime.h>` include at all - so it compiles under any backend, but that is unverified),
   Windows clang-cl (P4 item 2's rule for the new unit - `registry.cpp` is plain C++20, no intrinsics).
2. G0 (build-identical: `.text`/`.rodata` + kernel list equal) on the CUDA and HIP arms - the plan's per-commit
   gate for a flags-unchanged move; G1 is not owed (no behaviour path changed) unless the manager wants the
   belt-and-braces run.
3. The pre-existing host-env failures (pool_tasks_test, pool_cores_test; platform_numa_test's flakiness) are this
   container's NUMA/CPU-pool environment, shown pre-move; a card host should see them green or not at all.

## 6. Conflicts expected with each active branch

- **p3-memory-modes, p3-foreign-pressure, p3-pause-engine, p3-mem-thread-pregrow, int-p3c:** no line-level overlap
  expected - zero hunks in R12's range, zero added/deleted turbo names (section 1.2). Their 16664 hunk (the
  evict-conversations block after `std::vector<BSlot> bs`) carries `Turbo turbo;` and the fix-5 comment as context,
  and this move qualified that `Turbo turbo;` line (now 16558) and the skip-counter lines just below it (16576-
  16580) - a rebase may surface a trivial context conflict there (resolution: keep both sides - the qualified line
  and the branch's insertion); anchors shift, no semantic collision. The branches' bases differ from int-14c, so a
  rebase will shift anchors regardless; the split-map tool re-finds anchors as the file moves.
- **int-p5b:** no semantic collision either (its +25 lines add the rank fields; zero turbo-name edits), but it has
  the most context drift: its BSlot hunk inserts `int rank` directly after the `Turbo turbo;` line this move
  qualified (that line is the hunk's last context line before the insertion); its AdmReq hunk's context carries the
  qualified `turbo_key` line (now 20660) immediately below its insertion. Its serve-loop hunks are near (the
  qualified `req_turbo` 25181 and `turbo_key` 25216) but carry neither as context. All trivial, orthogonal
  additions - resolvable by keeping both sides.
- **p5-conv-identity:** no possible conflict - the branch does not touch generate.cpp.
- One note for whoever merges the split-map branch (`saguaro/q1-p4-split-map`, still not in this base's history):
  its line ranges are at int-14b; this move shifts generate.cpp by -93 lines net from 1493 on - its anchors re-find
  fine, but the map's R12 row and M4's generate.cpp slice are now spent (the code has a home).

## 7. Open questions

1. **M4 is complete as the map defines it** (R12 + the g_turbo_* globals; R11 went with p4-unit-1; the fold stays
   with experts/ until M12 per the map's own note). ARCH 8.1's target-state turbo/ (`saguaro::turbo::enabled(Feature,
   SeqView)`, `turbo/registry.toml`, the D-034 level) is future design work beyond the map's M4 row - not owed here.
2. **The split-map branch is still not in this branch's history.** The map was read via `git show` (copy at
   `scratch/p4/P4-SPLIT-MAP.md`, untracked) and `ref/P3-JOBS.md` is absent from this tree and its history (the
   split-map report says it stayed untracked there). The manager may want that branch merged first so the next P4
   unit re-finds anchors with `tools/gen_region_map.py` instead of by hand.
3. **The next unit is the manager's call.** After M1 (collides with every branch's Options/env/usage edits) and M4
   (done), the map's wave-1 candidates left are M2 (platform/ - R19 alone is a clean CPU slice, but the map's R18
   column names foreign-pressure and R25/R86 are device-coupled), M3 (obs/ - collision-free but five multi-unit
   "halves" to extract) and M5 (gpu/ - R26's tail carries every branch's hunk). Wave 2's M9 (sample/) is clean in
   the map's column but its R48 tail carries p3-foreign-pressure's/int-p3c's hunks and its row is also halves.
   Not decided here.
4. **The namespace:** `strata::turbo` follows the tree's convention (p4-unit-1's `strata::spec`); ARCH 8.1 names the
   target `saguaro::turbo`. A rename is a change, not a move - left for whenever the unit completes, flagged here.
5. **The report is committed against the plan's "untracked" note** - the run instruction's ("write it and commit
   it") and the house precedent's (REPORT-p4-unit-1.md, force-added past the shared `info/exclude` that names it,
   line 1739 here); the tracking status is the only deviation.

## 8. Rules checked / constraints honoured

- **No GPU:** no CUDA/HIP build or test binary, no engine, no `nvidia-smi`. CPU only; the metal_compat stub method
  for the syntax check (the tree's own compile gate for generate.cpp, minus the SAGUARO_HAVE_DFLASH2 paths the
  Metal build also leaves out - all 26 qualified lines and the moved block sit outside those guards).
- **Worktree containment:** every path relative; nothing outside the worktree read, listed or written (the one
  git-common-dir path came from git's own `git check-ignore` resolution, the house precedent's); scratch files
  under `scratch/p4/`; no `cd`, no `git stash`, no `pkill -f`/`pgrep -f`.
- **Commits:** one per step (`8b068d1acd` the move; this report to follow), `git add` of the named files only,
  never `git add -A`; no Co-Authored-By / Claude-Session / Assisted-by lines.
- **`serve/qfn_engine.py` untouched** (0-line diff), so `tools/saguaro/extract_qfn_engine.py` is not owed.
- **No sub-agents; no questions asked** (unattended); decided and carried through every step of the plan.
- The plan's named tests only, one at a time (section 3); no test weakened (registry_test is additive; the ctest
  suite grew by one, 129 -> 130).