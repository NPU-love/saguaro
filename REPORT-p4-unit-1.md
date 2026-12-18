# REPORT-p4-unit-1 - P4 item 1, first unit: the spec/ unit's first slice moved out of QFN main() (moves only)

PLAN-p4-unit-1. Base: `saguaro/q1-int-14c` (`3e8b7b5176`; generate.cpp 31,429 lines at this base - int-14b's 31,410
plus int-14c's 19-line p3-binding-probe addition at ~8627). Host: this worktree. **CPU only - no GPU, no engine run,
no nvidia-smi.** One move commit (`361cebfd63`); no cleanup commit was needed (the move forced none).

## 1. The unit, and why (the plan's per-branch check)

**The unit is `spec/` (the map's M8), moved as its collision-free, dependency-free slice: regions R04 + R11.**

The plan's method, run per branch (`git log --oneline saguaro/q1-int-14c..saguaro/q1-<b> --
engines/qfn/src/program/generate.cpp` + `git diff --stat` per branch):

| Branch | generate.cpp diff vs int-14c | What it edits (map regions) | spec/ collision |
|---|---|---|---|
| p3-grow-path | +691/-201 | R54-R58 give-way/admit/grow, R36 kvg_ensure, R41/R42, R61, R64, R74/R75, R78 pregrow, R79, R22, R32 | none |
| p3-force | +687/-193 | the load-plan / guarantee block (~R29-R30's neighbourhood) | none |
| p3-memory-modes | +878/-197 | the load plan block, settings read, dedicated step | none |
| p3-foreign-pressure | +1021/-497 | R18/R20 pressure globals, R54 give-way, R75 ram_pressure_tick, the giveway_step removal | none |
| p3-vision-loan-engine | +793/-193 | R47 stdin reader, R49 vl_*, R56, R66 lend, R69's vision half | none |
| p5-conv-identity | **no commits touch generate.cpp** | serve-side only (qfn_engine.py, server.py, tests) | none |
| p5-drop-line-protocol | **no commits touch generate.cpp** | wire/schema.toml, serve/engine_client.py, codecs | none |

A cross-check: not one of the five p3 branches' generate.cpp diffs so much as mentions
`draft|mtp|df2|dflash|lookahead|suffix|spec` outside two BSlot field comments (`draft{}`/`draft_ready` - R51, conv/ +
sched/, untouched by this move). Every other P4 unit's regions carry a P3 collision in the map's column (conv/:
grow-path; sched/: grow-path; serve/: line-protocol + vision-loan; sample/: the R60 verdicts are M9's own); spec/'s
R04/R11/R40/R45/R60/R69/R84/R91 carry none from the live branches. The plan's guess ("spec/ drafting is the likely
candidate") is what the branches confirm.

## 2. What moved (the move commit `361cebfd63`)

| What | From (this base) | To | Lines |
|---|---|---|---|
| `df2_vram_note` (R04 - the DFlash2 drafter's refusal note) | generate.cpp's anonymous namespace, 270-284 | `engines/qfn/src/spec/draft_glue.cpp` + `engines/qfn/include/strata/spec/draft_glue.hpp`, as `strata::spec::df2_vram_note` | 15 (comment + body) |
| `chain_tail` (R11 - the --lookup-chain draft tail) | generate.cpp, 1508-1515 | same, `strata::spec::chain_tail` | 8 |
| `extra_sources_reset` / `extra_sources_append` (R11) | generate.cpp, 1517-1523 | same, `strata::spec::` | 7 |
| generate.cpp | - | `#include "strata/spec/draft_glue.hpp"` + 11 call sites rewritten qualified (`strata::spec::`), arguments and positions unchanged | -46/+13 |
| `engines/qfn/CMakeLists.txt` | - | `strata_spec` gains `src/spec/draft_glue.cpp`; new `draft_glue_test` target + ctest name | +6/-1 |
| `engines/qfn/metal/CMakeLists.txt` | - | the Metal host-source list (which compiles the same generate.cpp) gains `spec/draft_glue.cpp` beside the other spec sources | +1 |
| `engines/qfn/src/spec/draft_glue_test.cpp` | new | the unit test (CPU only) | +105 |

**Verbatim:** the four bodies diffed against `HEAD~1`'s generate.cpp - byte-identical, the single exception the
`chain_tail` signature's `strata::spec::` qualification dropped because the new file is already in that namespace
(`scratch/p4/base_*.txt` vs `new_*.txt`, both diffs clean). No state struct was needed for this slice: all four are
free functions that captured nothing. The capturing spec lambdas were NOT moved, and why:

- `prompt_draft_kv` (R45's draft-kv half, generate.cpp 14551-14580): its captured state spans `GpuStage`/`stages`
  and `Prefill` - the structs the map's section 4.1 says must SPLIT (a change, not a move), and the map's M8 row
  itself says "the draft K/V (R45) and the draft-of (R69) touch the slot state - coordinate with M7's BSlot split"
  (M7 = conv/, not landed). It also cannot join the CPU-only `strata_spec` target: its body needs
  `prefill.hpp -> session.hpp -> <cuda_runtime.h>`, which a CPU-only library TU cannot include. A header-only move
  is possible but would ship untestable on CPU; deferred to the M7/M8 wave, where the state struct is designed once,
  with the split.
- `draft_next` (R84, 30772-30845): inside the solo decode path - `p3-delete-solo`/the map's M20 is slated to DELETE
  it. The map's rule: "P4 spending a move restructuring code about to go is wasted work."
- The R60 verdicts (`fl_dump_first`/`fl_verdict`/`pm_verdict`/`pm_collect`): the map's M9 (`sample/`) owns them
  (ARCH 8 puts Verify in sample/), not M8.
- The R91 lookahead block (9705-9740): `strata::core::RouterLookahead` - a file-tier prefetch predictor, not a token
  drafter (ARCH 8's spec/ is Drafters + Controller); the block is load-path code over `wt`/`src`/`drive` with
  `cudaMemcpy`, and M8 waits for M7 regardless. Deferred.

No behaviour change: same code, same call order; no moved body touches a device, a kernel, an env or a clock (a
string formatter reading one inline bool, vector math, and a walk of the CPU draft-source registry). G0's premise
holds: no compile flag changed anywhere (the CMake diff adds one source to `strata_spec` + one test target), so the
kernel targets are byte-identical inputs.

## 3. Tests run and their results (CPU only, one at a time)

| What | Command | Result |
|---|---|---|
| baseline configure + build (pre-move) | `cmake -S engines/qfn -B scratch/build-qfn-base -G Ninja` (CUDA off - no nvcc on this host) + `cmake --build` (all targets) | configure rc 0; full build rc 0 (297 targets) |
| baseline ctest (pre-move) | `ctest --test-dir scratch/build-qfn-base -j4` | **125/128** - the 3 failures are this host's NUMA/CPU-pool env tests: platform_numa_test, pool_tasks_test (180 s timeout), pool_cores_test |
| the new unit test | `./scratch/build-qfn-base/draft_glue_test` | **OK, rc 0** (chain_tail's shape + the 64-cap + the empty history; extra_sources reaching a registered source; df2_vram_note on both `geo::kQwen4` arms) |
| post-move build | `cmake` reconfigure + `cmake --build scratch/build-qfn-base` (all targets) | rc 0 (298 targets) |
| post-move ctest | `ctest --test-dir scratch/build-qfn-base -j4` | **127/129** - draft_glue_test OK; the failing set is the baseline's (pool_tasks_test timeout, pool_cores_test; platform_numa_test is load-flaky - it passed under -j4 and failed alone, as it did pre-move: same env cause) |
| generate.cpp compiles clean | `g++ -std=c++20 -fsyntax-only -DSTRATA_VERSION ... engines/qfn/src/program/generate.cpp` over the engine's includes + runtime/mem/include + a stub `cuda_runtime.h` (the src/gpu/fake/compat stub extended in `scratch/p4/stub/` - the p3 branches' stub method) | **rc 0, 0 errors - before AND after the move** (the edited 31K-line TU compiles clean) |
| verbatim check | `diff` of each moved body against `HEAD~1`'s generate.cpp | clean (the one qualification note above) |
| source-text pins | `grep -rln 'df2_vram_note\|chain_tail\|extra_sources' serve/ tools/ tests/` | **no match** - no test pins any moved name; the serve pins read format strings and flags, none moved (test_new_engines_ui.py's QFN_SRC pins checked by hand: flags parser + STAT/INFO formats, untouched) |

No other test modules were run (the plan names the build, ctest and the launch-order check; the serve/tools suites
were not run - nothing outside engines/qfn changed, and no test names the moved code). The five generated-file
checks are not owed: no generated file (wire codecs etc.) is touched.

## 4. The launch-order check the plan asks for

**No launch-trace test exists in this tree** (searched `tests/`, `engines/qfn/tests/`, `serve/`, `tools/` for
launch-trace/launch-order/kernel-order; the only trace is `saguaro_ring_trace`, generate.cpp's SIGUSR1 debug
tracer, not a test). What was checked instead, for "no kernel launch order changes":

1. The moved bodies contain no kernel launch, no CUDA call and no device interaction at all (read and diffed -
   section 2), so they cannot reorder a launch.
2. The 11 call sites are the same statements in the same positions with the same arguments - only the callee's
   qualification changed.
3. No compile flag, kernel source, or kernel-target input changed (the CMake diff, section 2): every kernel TU's
   inputs are byte-identical, which is G0's own criterion (build-identical `.text`/kernel list) - the card-side
   G0/G1 confirmation is the manager's (section 5).

## 5. GPU work owed to the manager (listed, not run)

1. The `strata` target's real builds with the moved file: CUDA (nvcc), HIP (hipcc), Metal (macOS - the
   metal/CMakeLists.txt list change is compile-unverified here: no macOS on this host), Windows clang-cl (P4 item
   2's rule for the new unit - `draft_glue.cpp` is plain C++20, no intrinsics).
2. G0 (build-identical: `.text`/`.rodata` + kernel list equal) on the CUDA and HIP arms - the plan's per-commit
   gate for a flags-unchanged move; G1 is not owed (no behaviour path changed) unless the manager wants the
   belt-and-braces run.
3. The three pre-existing host failures (platform_numa_test, pool_tasks_test, pool_cores_test) are this container's
   NUMA/pool environment, shown pre-move; a card host should see them green or not at all.

## 6. Conflicts expected with each active branch

- **p3-grow-path, p3-force, p3-memory-modes, p3-foreign-pressure, p3-vision-loan-engine:** no line-level overlap
  expected - their generate.cpp hunks are in the load-plan block, the give-way/admit/grow zone (17342-18625 at the
  map's base), the pressure/vision regions and the stdin reader;   this move touches 270-284, 1508-1523 and 11 call sites (7540, 28301-28302, 28431, 28721, 30339, 30343,
  30696-30698, 30905, 31034). The p3 branches' bases differ
  from int-14c, so a rebase will shift anchors, not collide; the split-map tool re-finds anchors as the file moves.
- **p5-conv-identity, p5-drop-line-protocol:** no possible conflict - neither branch touches generate.cpp.
- One note for whoever merges the split-map branch (`saguaro/q1-p4-split-map`, not in this base's history): its
  line ranges are at int-14b; this move shifts generate.cpp by -32 lines from 285 on (the two deletions) - its
  anchors re-find fine, but the map's R04/R11 rows are now spent (the code has a home).

## 7. Open questions

1. **The split map is not in this branch's history.** `docs/dev/P4-SPLIT-MAP.md` + `tools/gen_region_map.py` live
   on `saguaro/q1-p4-split-map` (merged nowhere near int-14c); this job read the map via `git show` and kept a copy
   at `scratch/p4/P4-SPLIT-MAP.md` (scratch/, untracked). The manager may want that branch merged first so the next
   P4 unit re-finds anchors with the tool instead of by hand.
2. **M8's remaining regions need M7 (conv/) first** (the map's own dependency, for the BSlot split): R40 (MTP
   rows), R45 (draft K/V - `prompt_draft_kv`), R60's spec half, R69's draft half, R84 (`draft_next` - wait for
   p3-delete-solo), R91's lookahead half. This unit took the slice that needs neither M7 nor any P3 job.
3. **`prompt_draft_kv`'s eventual home:** header-only under `include/strata/spec/` (the program-glue convention)
   with the explicit state struct designed with M7's BSlot split, or a `strata_spec`-adjacent TU once the
   prefill.hpp/cuda_runtime.h coupling is resolved. Flagged, not decided here.
4. The report is committed against the plan's "untracked" note - the run instruction's ("write it and commit it")
   and the house precedent's (REPORT-p5-engine-client.md, REPORT-p5-drop-line-protocol.md, both committed past the
   shared exclude); the tracking status is the only deviation. `REPORT-p4-unit-1.md` is force-added past the shared
   `info/exclude` (line 1725 names it), the house way.

## 8. Rules checked / constraints honoured

- **No GPU:** no CUDA/HIP build or test binary, no engine, no `nvidia-smi`. CPU only; the CUDA-toolkit-free stub
  method for the syntax check.
- **Worktree containment:** every path relative; nothing outside the worktree read, listed or written (the one
  git-common-dir path came from git's own `git check-ignore` resolution, the split-map report's precedent);
  scratch files under `scratch/p4/`; no `cd`, no `git stash`, no `pkill -f`/`pgrep -f`.
- **Commits:** one per step (`361cebfd63` the move; this report to follow), `git add` of the named files only,
  never `git add -A`; no Co-Authored-By / Claude-Session / Assisted-by lines.
- **`serve/qfn_engine.py` untouched** (0-line diff), so `tools/saguaro/extract_qfn_engine.py` is not owed.
- **No sub-agents; no questions asked** (unattended); decided and carried through every step of the plan.
- The plan's named tests only, one at a time (section 3); no test weakened (the new test is additive; the ctest
  suite grew by one).