# FIX-REPORT.md - pass-12 review-fix run

Replaces the pass-10 round's report (697eacd2c4) - passes 11 and 12 were review-only rounds, each committing
REVIEW-RESULT.md with no code change. Every finding of `REVIEW-RESULT.md` (pass 12, `c133b0562b`, review of
`git diff edc1808e66..db36978821`, HEAD was `db36978821` at review time) answered finding -> what changed or why
not. **No code changed this round**: the review's "Code review" section found no new defects and lists no nits (no
nits section because there are none), and its single FIX-FIRST item F1 is a manager act that no coder round inside
this worktree can close - re-verified first-hand this round against the tree and the git history, not from prior
rounds' memory.

## F1 (FIX-FIRST, plan conformance): PLAN 2(b) "a header both use" - the bench never adopts the shared core

**NO CHANGE - not fixable in this worktree; the resolution is a manager act.** Re-verified first-hand this round:

- `git ls-tree HEAD tools/bench` is empty; the only "bench" entries in `tools/` are unrelated python files
  (maya_bench.py, needle_bench.py, test_bench.py, test_maya_bench_compare.py) - `tools/bench/vmm_remap_bench.cu`
  is not in this worktree.
- The bench lives only on the unmerged sibling `saguaro/q1-p25-remap-bench` (`git ls-tree` of that ref's
  `tools/bench/` = `README.md` + `vmm_remap_bench.cu`, added by sibling commits `1fb54f73e8`/`ced57022ca`, neither
  in this branch's history), the merge-base is `d252157ace` (a real diverged merge with P2.5's own history and
  review state), and the adoption has not happened there either (`git grep -l binding_selftest
  saguaro/q1-p25-remap-bench -- tools/` rc 1 - no match).
- `REPORT-vmm-remap.md` - the report the verdict rows would be filled from - exists nowhere in the repo's history
  (`git log --all -- '*REPORT-vmm-remap*'` = 0 commits); ref/P3-BREAKDOWN.md Q1 lists this job as waiting on it
  with Deps = P2.5.
- The shared-core half of 2(b) is done and is the best achievable state here: `binding_selftest_core.hpp` exists,
  names the bench as the intended second consumer (`:2-5`), is used by the engine's self-test
  (`runtime/mem/src/binding_selftest.cpp:13,21`) and its CPU test, and carries the device pin (`:116-137`) and the
  pin fail-fast (`:123-137`) the bench inherits for free at adoption.

Why a coder round cannot close it (the review's own scoping, confirmed): pulling the bench in from the sibling
would (a) create a diverged add/add of `tools/bench/vmm_remap_bench.cu` that conflicts at precisely the merge the
resolution depends on, (b) ship a GPU-only adaptation unverifiable on this CPU-only box (cards off-limits this run),
and (c) preempt an integration judgment the manager reserved - the sibling's `selftest()` is a richer on-card
variant (captured-graph replay, kernel-side checksum, vmm_access, configurable n, the bench's own driver-API
wrappers) per the pass-4/7/9 first-hand reads, so "both use" is a decision at P2.5's merge, not a drop-in. The
manager's `PLAN-UPDATE-manager-remap-verdicts.md` re-scoped 1(b) only ("this overrides the brief for 1(b) only");
re-scoping 2(b) via a PLAN-UPDATE is likewise a manager act a coder cannot write.

**Resolution for the manager (one of, per the review's F1):**
(a) merge P2.5 and have the bench adopt `binding_selftest_map_checksum_unmap()`
(`binding_selftest_core.hpp:110`), deciding the fate of its richer on-card steps - the bench then inherits the
device pin (`:116-137`) and the pin fail-fast (`:123-137`) for free; or
(b) re-scope 2(b) with a PLAN-UPDATE as was done for 1(b).

## Code review - no new defects found

Nothing to fix: the review's "Code review: no new defects" section lists no findings (choose() correctness against
ARCH 5.5 + Q11, the all-Unknown verdict table, the self-test's pin/release/fail-fast, feature-OFF dormancy, the
stderr-only load line, the Metal link fix at `engines/qfn/metal/CMakeLists.txt:139-142`, the CUDA/HIP wiring at
`engines/qfn/CMakeLists.txt:1000-1001`, the generated-file 0-line diffs are all re-verified green by the reviewer
this round; none asked for change).

## Nits

The review lists none.

## Observations answered

- O1 (process, the twelfth pass): acknowledged. The loop has converged on the one manager-act blocker; the review's
  recommendation stands - take the manager act (F1's (a) or (b)) rather than queue another round, since a
  thirteenth review of an unchanged tree can only reproduce this verdict.
- O2: confirmed - when the manager fills `kRemapVerdictTable` (`binding.hpp:102-113`) from `REPORT-vmm-remap.md`
  after CB0, `runtime/mem/tests/binding_selftest_fake_test.cpp`'s "verdict Unknown -> pointer_table" pin at
  `:83-96` (re-read this round: the verdict-Unknown check `:83-87`, the pointer_table check `:88-92`, the
  self-test-dormant check `:93-96`) must be updated in the same commit - a cuda/linux `ok` row + the fake's VMM +
  passing self-test would make the fake's probe reach `remap`; `binding_test.cpp`'s structure checks survive the
  fill by design. Nothing owed in the tree now.

## Plan conformance

Every numbered item done (committed) or manager-blocked: 1(a) `2eba1e8b7a`/`d594673dd0`; 1(b) done per the
manager's `PLAN-UPDATE-manager-remap-verdicts.md` text (graded against that text per its own instruction)
`d594673dd0`; 1-fallback `2eba1e8b7a`; 2 - self-test + shared core done (`f8407d94f3`), bench adoption missing
(F1, manager act); 3 `dd423717c1`; 3-tests `mem_binding_test` + `gpu_fake_binding_selftest_test` both green;
report `REPORT-p3-binding-probe.md` with "Rules checked" + the GPU smoke left to the manager (CB1).

## Tests re-run (the plan's list only, one at a time, all CPU - no GPU, no engine, no nvidia-smi)

- `ninja scratch/build mem_binding_test gpu_fake_binding_selftest_test` - rc 0, "no work to do" (tree unchanged
  since the pass-12 review, which committed REVIEW-RESULT.md only); log `scratch/fix12_build.log`.
- `mem_binding_test` - PASS, "79 checks OK" (direct); log `scratch/fix12_binding.log`.
- `gpu_fake_binding_selftest_test` - PASS, "self-test 10/10 on gpu::fake; unpinnable device fails fast; probe ->
  pointer_table, verdict Unknown" (direct); log `scratch/fix12_fakeselftest.log`.
- `tools/check_hip_compat.py` - PASS, rc 0 ("every CUDA name and header the HIP build compiles has a mapping, no
  inline PTX, no void* arithmetic, and no CUDA-only declaration the HIP build uses"); the `<string>:1 SyntaxWarning`
  is pre-existing (the tool is untouched by this diff); log `scratch/fix12_hipcompat.log`.

## GPU work left to the manager (CB1 - none run here)

1. The engine's CUDA + HIP builds: `binding_selftest.cpp` in `strata_engine` + the load line in `generate.cpp` are
   not compiled on this CPU-only box (the `gpu_fake_binding_selftest_test` fake-compat compile is a proxy, not a
   substitute).
2. The Mac/Metal build+link: `strata_metal_host` now carries `binding_selftest.cpp`
   (`engines/qfn/metal/CMakeLists.txt:139-142`).
3. The on-card load-line smoke: `binding CUDA<n>: ...` once per device on stderr (`generate.cpp:8643`) with the
   expected binding (today `pointer_table` on CUDA/HIP Linux, `copy` on Metal/Windows, every reason naming the
   Unknown verdict) and the self-test NOT running while the table is Unknown; plus the multi-device pin/fail-fast
   once verdicts land.
4. P2.5's CB0 card runs -> `REPORT-vmm-remap.md` -> fill `kRemapVerdictTable`'s verdict+date rows (in the same
   commit, update `binding_selftest_fake_test.cpp:83-96`'s pin per O2; `binding_test.cpp`'s structure checks survive
   the fill by design), and merge P2.5 + have the bench adopt `binding_selftest_map_checksum_unmap` - which closes
   F1. The D-025 pointer-table <= 0.5 % A/B (`p3-pointer-table`) rides with it.

Rules checked: PERF-7 (ref/SPEC-saguaro.md:219 - unchanged, no code changed), D-025, ARCH 5.5/20, Q11; 1(b) graded
against the manager's PLAN-UPDATE text per its own instruction; no new rule surface. No GPU, no engine, no
nvidia-smi; no path outside the worktree (the sibling inspected via git object reads only); relative paths only; no
cd, no git stash, no git add -A; no sub-agents; no questions asked; no attribution lines.