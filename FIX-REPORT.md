# FIX-REPORT - p3-binding-probe, review pass 4 fixes (REVIEW-RESULT.md, verdict FIX-FIRST)

Scope: every finding of REVIEW-RESULT.md (the pass-4 independent re-review, diff edc1808e66..5dbd078bc9 at HEAD
cc33c72358), each answered finding -> what changed or why not. This report supersedes the pass-3 fix round's
FIX-REPORT (5dbd078bc9), whose answers the pass-4 review re-verified and confirmed ("The code is correct - I found
no new defect"). **No code commit this round**: the review found no new defect and no open nit - its two FIX-FIRST
items are the brief's binding plan-conformance rule applied to PLAN items 1(b)/2(b), and both are blocked by the
same upstream dependency (P2.5), whose outputs (`REPORT-vmm-remap.md`, `tools/bench/vmm_remap_bench.cu`) exist
nowhere in this repo and which need GPU card runs this CPU-only job may not do; the review scopes both to manager
acts ("no further coder round inside this worktree can close them"). Every blocking claim was re-verified
independently this round against the tree, the git history and the sibling branch's refs (not the prior reports'
memory), and the pass-4 review's own evidence was spot-checked in the tree. The three landed fixes (efb7defe72
Metal link, 25f07639cf device pin, e09924f3dd pin fail-fast) are confirmed present and were re-run green by the
review on this exact code state. CPU only throughout: no GPU binary run, no engine, no nvidia-smi; every path
inside the worktree (the sibling-branch reads are in-repo git history); temp files + logs under scratch/; only the
plan's test modules, one at a time; no sub-agents, no questions asked; serve/qfn_engine.py untouched (nothing
changed under it, so no extraction applies).

## Finding 1 (HIGH) - PLAN item 1(b): the verdicts were never copied from REPORT-vmm-remap.md

**No change - the data to copy does not exist anywhere in the repo, and producing it needs GPU runs this job may
not do. The resolution is a manager act. Re-verified independently this round:**

- `git log --all --oneline -- '*REPORT-vmm-remap*'` -> 0 commits: the report is absent from this branch, from
  every branch, and from the whole repo's history.
- `git ls-tree -r HEAD --name-only` has no file matching `remap` (the table's own comments name the absence).
- The sibling branch `saguaro/q1-p25-remap-bench` carries `tools/bench/vmm_remap_bench.cu` + `README.md` but no
  `REPORT-vmm-remap.md`; its own REPORT-p25-remap-bench.md:106-107 states that report is "the card runs' product"
  (one table per card for items 1-5a, the verdict per backend and OS, the raw CSVs), and its history is the tool's
  build + review fixes with no card runs there either - so the verdicts exist nowhere, measured or unmeasured.
- ref/P3-BREAKDOWN.md:26 (Q1): p3-binding-probe waits on `REPORT-vmm-remap.md`; :71 names this job's deliverable
  as the "compiled per-backend verdict table from REPORT-vmm-remap.md" with Deps = **P2.5** (Q1); :196: the report
  + bench are "P2.5's worktree" (the manager copies them into the job's ref/ when they exist).

**Why the table is not changed anyway.** `kRemapVerdictTable` (runtime/mem/include/saguaro/mem/binding.hpp:100-111)
ships every row `RemapVerdict::unmeasured` with date "pending"/"n/a" - the conservative stopping point the review
endorses: `choose()` never returns remap on an unmeasured backend (binding.hpp:145-153), pinned by
runtime/mem/tests/binding_test.cpp:61-71 (every row unmeasured) + :112-119 (shipped table: no backend remaps).
Filling the verdict + date rows with anything would be inventing measurements: `ok` would enable remap on hardware
where nothing was measured - exactly the state the all-unmeasured table exists to prevent - and `fail` would
equally assert a measurement that never happened. The table's own comments (binding.hpp:79-83, :98-99) already
name it the single place P2.5's verdicts + dates go, so the fill is a self-documenting one-row-per-backend edit.

**What the manager does (the review's resolution, unchanged):** run P2.5's card runs -> REPORT-vmm-remap.md -> fill
the `verdict` + `date` rows (binding.hpp:100-111, one row per backend) and update `mem_binding_test`'s
shipped-table expectations (binding_test.cpp:61-71, :112-119) in the same commit - or re-scope the plan to move
the fill into its own item. Until then the shipped state is correct: nothing remaps, the self-test stays dormant
(runtime/mem/src/binding_selftest.cpp:40-44 runs it only where VMM + verdict `ok`), every load line names the
unmeasured verdict.

## Finding 2 (HIGH) - PLAN item 2(b): "a header both use" - the bench does not adopt the shared core

**No change - the bench is not in this worktree, so "both use" is unachievable here; merging P2.5's tool into
this int-14b-based branch is the manager's integration call (the review: "Not closable by a coder round here").
Re-verified independently this round:**

- `git ls-tree HEAD tools/` -> no `bench` entry; `tools/bench/` does not exist in this tree.
- The bench exists only on the unmerged sibling branch `saguaro/q1-p25-remap-bench` (`git ls-tree` of that
  branch: `tools/bench/vmm_remap_bench.cu` + `README.md`; tip 0b014d67b8).
- ref/P3-BREAKDOWN.md:26 (Q1) says the two are meant to meet at P2.5's finish; :196 places both in P2.5's worktree.

**New this round - first-hand read of the bench's loop on the sibling branch** (excerpt kept at
scratch/fix4_bench_selftest_excerpt.txt): the bench's own `selftest()` (vmm_remap_bench.cu:1144-1238 on the
sibling) is the same reserve-once -> per-iteration map / checksum / unmap skeleton as
`binding_selftest_map_checksum_unmap()`, but a richer on-card variant: a captured checksum graph replayed each
iteration (`fill_k` + `partial_k`/`reduce_k` via `cudaGraphLaunch`), a configurable `--selftest-n` chunk count,
an explicit `vmm_access` step, a per-iteration pass counter, and a kernel-side `expected_checksum` where the
shared core does a host-side pattern write + read-back checksum. So the adoption at P2.5's merge is an
integration judgment - how far the bench's on-card harness folds into the shared skeleton - not a drop-in
substitution; the core's own header comment (binding_selftest_core.hpp:13-17) already draws that line: the core
is "the correctness skeleton both share", the on-card captured-graph replay + D-025 stall check are ARCH 20
items 2/3/5a and the manager's. Editing the bench from here would also mean editing a file that belongs to
another branch's pending integration, duplicating a 1400-line tool into this branch and guaranteeing a merge
collision - the opposite of the review's sequencing.

**What is done for it (unchanged, re-confirmed in the tree).** The shared core exists and is the single
implementation the engine's self-test uses: binding_selftest_core.hpp:109
`binding_selftest_map_checksum_unmap()`, whose header comment (:1-5) names the bench as the intended second
consumer ("this header holds that code so the bench (P2.5) and the engine's self-test share it instead of
copying it"). At adoption the bench inherits the device pin (25f07639cf) and this round's fail-fast guard
(e09924f3dd) for free - both live in the shared core.

**What the manager does (the review's resolution):** at P2.5's merge, replace/align the bench's self-test loop
with a call to `binding_selftest_map_checksum_unmap()` - or re-scope. No commit inside this worktree can
complete either half.

## Finding 3 (observation) - process note for the manager: acknowledged, nothing in the tree

The review's sequencing note - the plan was dispatched on a base where its own binding dependency (P2.5's
`REPORT-vmm-remap.md`, ref/P3-BREAKDOWN.md:26 Q1) could not be satisfied, so the job necessarily ships finding
1's open half; "run P2.5 first, or split the verdict fill into its own item" - is a manager-facing process
observation about the next plan of this shape, not a code finding. Recorded here; nothing to change in the tree.

## Verified-fixed items - confirmed by the review, spot-checked in the tree this round

- **The Metal link - efb7defe72.** Re-read: engines/qfn/metal/CMakeLists.txt:141-142 adds
  `runtime/mem/src/binding_selftest.cpp` to `strata_metal_host`, the archive that also holds `${S}/core/vmm.cpp`,
  so the probe's VMM-stub calls resolve within one archive; on Metal the probe answers `copy` via vmm.cpp's
  no-VMM stubs. The Mac build/link itself stays the manager's.
- **The self-test's device pin + fail-fast - 25f07639cf + e09924f3dd.** Re-read:
  binding_selftest_core.hpp:109-136 - for `dev >= 0` the current device is saved (`cudaGetDevice`), pinned to the
  window's (`cudaSetDevice(dev)`) for the reserve + cycle loop, restored on every exit path via the local
  `DeviceGuard`; a pin that cannot be taken returns false with a naming reason *before* any cycle runs. Dormant
  while the table is all-unmeasured, so feature-OFF behaviour is unchanged.
- The review re-ran both CPU tests, tools/check_hip_compat.py and the two compile proxies (metal syntax, the
  generate.cpp load-line block) on this exact code state: all PASS. Nothing further owed.

## Tests re-run (the plan's list only, one at a time, all CPU)

- `ninja -C scratch/build mem_binding_test gpu_fake_binding_selftest_test`: rc 0, "no work to do" (no code
  changed this round; scratch/fix4_build.log).
- `ctest --test-dir scratch/build -R '^mem_binding_test$'`: PASS - test #8 (0.02 s; scratch/fix4_binding_test.log).
- `ctest --test-dir scratch/build -R '^gpu_fake_binding_selftest_test$'`: PASS - test #83 (1.19 s;
  scratch/fix4_selftest.log) - 10/10 cycles twice on the fake's VMM, unpinnable device fails fast, probe ->
  `pointer_table` with the unmeasured verdict.
- `/opt/llm/saguaro/.venv/bin/python tools/check_hip_compat.py`: rc 0 - "every CUDA name and header the HIP build
  compiles has a mapping, no inline PTX, no void* arithmetic, and no CUDA-only declaration the HIP build uses"
  (scratch/fix4_hip_compat.log; the `<string>:1` SyntaxWarning is pre-existing/environmental, as in every prior
  round). No code changed, so no new CUDA name to scan.

No GPU, no engine, no nvidia-smi; no CUDA/HIP test binary run. No test weakened; nothing changed from "answered"
to "refused/fails" (no test file touched this round).

## GPU work left to the manager (not run here, per the no-GPU rule; unchanged from the prior rounds)

1. The engine's CUDA + HIP builds: `binding_selftest.cpp` compiles into `strata_engine`
   (engines/qfn/CMakeLists.txt:1000-1001) and `generate.cpp` carries the load line (:8630-8646) - neither is
   compiled on this CPU-only box; the fake-compat and Metal syntax checks are proxies, not substitutes.
2. The Mac/Metal build: the link fix (efb7defe72) is in and the TU passes the metal_compat syntax proxy; build,
   confirm the link, and that the load prints `binding CUDA0: copy (...)` on Metal.
3. The on-card load-line smoke: one `binding CUDA<n>: ...` line per device; today `pointer_table` on CUDA/HIP
   Linux, `copy` on Metal/Windows, every reason naming the unmeasured verdict; the self-test must NOT run while
   the table is unmeasured. With the verdicts landed, this is also where the device pin + fail-fast first run
   across more than one device.
4. P2.5's remap measurement (the card runs of tools/bench/vmm_remap_bench.cu -> `REPORT-vmm-remap.md`): fill
   `kRemapVerdictTable`'s verdict + date rows (finding 1's resolution, with binding_test.cpp's shipped-table
   checks updated in the same commit), have the bench adopt `binding_selftest_core.hpp` (finding 2's resolution -
   it inherits the pin + fail-fast guard for free), and merge P2.5 with this branch. Until then no device remaps -
   the conservative shipped state.

## Commits this run

- None - no code changed: the review found no new defect, the two FIX-FIRST items are upstream-blocked (findings
  1/2 above, each with the manager's resolution), and the observation (finding 3) has nothing in the tree.
- (this report) - FIX-REPORT.md (tracked since the pass-2 round; a plain `git add` - no exclude applies).

Rules checked: PERF-7 (ref/SPEC-saguaro.md:219 - the probe + load line keep their reviewed behaviour; the
<= 0.5 % pointer-table A/B remains P2.5/p3-pointer-table's measurement), D-025, ARCH 5.5/20, Q11/DECISIONS-ken-p3
(cited by the code's contracts). Conventions: no GPU, no engine, no nvidia-smi; worktree containment (every path
read/written inside; the sibling-branch reads are in-repo git history); relative paths only; no cd / cd ..; no
git stash; temp files + logs under scratch/; only the plan's test modules, one at a time; named-path commits, no
`git add -A`; no sub-agents; no questions asked; no attribution lines.