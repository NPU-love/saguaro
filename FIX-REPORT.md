# FIX-REPORT - p3-binding-probe, review pass 2 fixes (REVIEW-RESULT.md, verdict FIX-FIRST)

Scope: every finding of REVIEW-RESULT.md (pass 2, diff edc1808e66..1181571a7d), each answered finding -> what
changed or why not. This report supersedes the pass-1 fix run's FIX-REPORT (1181571a7d), whose answers to pass-1
findings 1/4/5/6 the pass-2 review confirmed. **No code was changed this round, and that is the finding**: the
review itself scopes both FIX-FIRST items to manager acts whose inputs do not exist anywhere in this worktree -
every blocking claim was re-verified independently below (tree + git history, not the previous report's memory),
the plan's test list was re-run one at a time (all PASS), and nothing else changed because the review found no new
code defects ("both fixes landed are correct, and everything else below passed") and marks both nits "no action
owed". CPU only throughout: no GPU binary run, no engine, no nvidia-smi; every path inside the worktree (the
sibling-branch reads are git history, in-worktree); temp files + logs under scratch/; only the plan's test modules,
one at a time; no sub-agents, no questions asked; serve/qfn_engine.py untouched (0-line diff - nothing changed
under it, so no extraction applies).

## Finding 1 (HIGH, carried from pass 1) - PLAN item 1(b): the verdicts were never copied from REPORT-vmm-remap.md

**No change - the data to copy does not exist anywhere in the repo, and producing it needs GPU runs this job may
not do. The resolution is a manager act (the review: "no further coder round inside this worktree can close
them"); every blocking claim re-verified independently this round:**

- `git log --all --oneline -- REPORT-vmm-remap.md` -> empty: the report is absent from this branch, from every
  branch, and from the whole repo's history (including the sibling `saguaro/q1-p25-remap-bench`).
- Glob over the working tree for `**/vmm_remap*` and `**/*vmm-remap*` -> no files.
- The sibling branch's own report says so itself (`git show saguaro/q1-p25-remap-bench:REPORT-p25-remap-bench.md`,
  :106-108): the runs produce the per-card figures "for **REPORT-vmm-remap.md** (P2.5's exit: one table per card
  for items 1-5a, the verdict per backend and OS, the raw CSVs) - that report is the card runs' product, not this
  worktree run's." The verdicts are the unmeasured output of card runs that have not happened (no GPU runs on that
  branch either).
- ref/P3-BREAKDOWN.md:26 (Q1): "p3-binding-probe, p3-conv-owned-kv and p3-pointer-table wait for
  REPORT-vmm-remap.md"; :71 names this job's deliverable as the "compiled per-backend verdict table from
  REPORT-vmm-remap.md".

**Why the table is not changed anyway.** `kRemapVerdictTable` (runtime/mem/include/saguaro/mem/binding.hpp:100-111)
ships every row `RemapVerdict::unmeasured` with date "pending"/"n/a" - the conservative stopping point the review
endorses: `choose()` never returns remap on an unmeasured backend (binding.hpp:145-153), pinned by
runtime/mem/tests/binding_test.cpp:61-71 + :112-119. Filling the verdict + date rows with anything would be
inventing measurements: `ok` would enable remap on hardware where nothing was measured - exactly the state the
all-unmeasured table exists to prevent. The table's own comments (binding.hpp:79-83, :98-99) already name it the
single place P2.5's verdicts + dates go, so the fill is a self-documenting one-row-per-backend edit.

**What the manager does (the review's resolution, unchanged):** run P2.5's card runs -> REPORT-vmm-remap.md ->
fill the `verdict` + `date` rows (binding.hpp:100-111, one row per backend) and update `mem_binding_test`'s
shipped-table expectations (binding_test.cpp:61-71, :112-119 - its checks loop over the table and pin today's
all-unmeasured state) in the same commit - or re-scope the plan to move the fill into its own item. Until then the
shipped state is correct: nothing remaps, the self-test stays dormant, every load line names the unmeasured
verdict.

## Finding 2 (HIGH, carried from pass 1) - PLAN item 2(b): "a header both use" - the bench does not adopt the shared core

**No change - the bench is not in this worktree, so "both use" is unachievable here; merging P2.5's tool into this
int-14b-based branch is the manager's integration call (the review: "Not closable by a coder round here").
Re-verified independently this round:**

- `git ls-tree HEAD tools/bench` -> empty; `tools/bench/` does not exist in this tree (no such directory; the
  `**/vmm_remap*` glob finds nothing). The bench (tools/bench/vmm_remap_bench.cu) exists only on the unmerged
  sibling branch `saguaro/q1-p25-remap-bench` (`git ls-tree saguaro/q1-p25-remap-bench tools/bench` -> the tree;
  commits 1fb54f73e8..a1934675b9 via `git log --all -- tools/bench/vmm_remap_bench.cu`).
- ref/P3-BREAKDOWN.md:26 (Q1) says the two are meant to meet at P2.5's finish.

**What is done for it (unchanged from the pass-1 fix run, re-confirmed in the tree).** The shared core exists and
is the single implementation the engine's self-test uses: binding_selftest_core.hpp:104
`binding_selftest_map_checksum_unmap()`, whose header comment (:1-5) names the bench as the intended second
consumer ("this header holds that code so the bench (P2.5) and the engine's self-test share it instead of copying
it"). The adoption point is ready.

**What the manager does (the review's resolution):** at P2.5's merge, replace the bench's own self-test loop with a
call to `binding_selftest_map_checksum_unmap()` - the bench then inherits the device pin (25f07639cf, which lives
in the shared core) for free - or re-scope. No commit inside this worktree can complete either half.

## O3 (nit) - the device pin's failure path proceeds unpinned: no change

The review classifies it "no action owed" and spells out why: if `cudaGetDevice` or `cudaSetDevice(dev)` fails,
`dg.held` stays false and the cycle loop still runs - `cudaMemcpy` then targets the wrong current device against a
window reserved on `dev`, which fails the self-test (a conservative binding fallback), so the failure mode is
safe. The suggested touch (fail fast with a "could not pin device N" reason) is "a future touch ... Dormant until
the verdicts land; not worth a commit now." Decided not to commit it anyway, for three reasons:

1. It changes a diagnostics-only path no CPU test can exercise: the fake's `cudaGetDevice`/`cudaSetDevice`
   (src/gpu/fake/gpu_fake.cpp:201-216) fail only on invalid input, and the fake test runs the self-test on the
   valid device 0 - a fail-fast branch would ship untested.
2. It is dormant: `binding_probe` runs the self-test only where VMM + verdict ok
   (runtime/mem/src/binding_selftest.cpp:41-44), and the table is all-unmeasured, so the pin never executes today.
3. The first moment the path is observable is the manager's multi-device on-card smoke once the verdicts land (GPU
   list item 3 below) - that is where the "could not pin device N" reason belongs, exercised on real hardware in
   the same window as finding 1's fill. Committing unverifiable dormant-code changes now adds risk without
   testable benefit.

## O4 (observation) - process note for the manager: acknowledged, no action

The review's sequencing note (the plan was dispatched on a base where its own binding dependency - P2.5's
REPORT-vmm-remap.md, ref/P3-BREAKDOWN.md:26 Q1 - could not be satisfied, so the job necessarily ships finding 1's
open half) is a manager-facing process observation, not a code finding: nothing in the tree to change. Recorded
here for the next plan of this shape: run P2.5 first, or split the verdict fill into its own item.

## Pass-1 findings - confirmed fixed by the review, nothing further owed

- Finding 1 (HIGH, the Metal link) - FIXED efb7defe72, re-verified by the review against the tree and by its own
  independent compile proof (`g++ -fsyntax-only -DSAGUARO_GPU_METAL=1` over runtime/mem/src/binding_selftest.cpp
  with metal_compat first, rc 0, scratch/review_metal_syntax.log). The Mac build/link stays the manager's.
- Finding 4 (nit, the self-test's device) - FIXED 25f07639cf, re-verified; the set/restore branch (cur != dev) is
  card-side and lands with the manager's on-card smoke once the verdicts do.
- Findings 5/6 - the review confirmed both answers (`~VmmRange` releases on every exit path,
  engines/qfn/include/strata/core/vmm.hpp:52; tools/check_hip_compat.py's src/-scoped scans are by design). No
  action owed.

## Tests re-run (the plan's list only, one at a time, all CPU)

- scratch/build up to date: `cmake --build scratch/build --target mem_binding_test gpu_fake_binding_selftest_test`
  rc 0, "ninja: no work to do" - the binaries match the tree (nothing was edited this round; scratch/fix2_build.log).
- `ctest --test-dir scratch/build -R ^mem_binding_test$`: PASS - test #8; direct run: 67 checks OK
  (scratch/fix2_binding_test.log).
- `ctest --test-dir scratch/build -R ^gpu_fake_binding_selftest_test$`: PASS - test #83, 1.03 s; direct run:
  "self-test 10/10 on gpu::fake; probe -> pointer_table, verdict unmeasured" (scratch/fix2_selftest_test.log).
- `/opt/llm/saguaro/.venv/bin/python tools/check_hip_compat.py`: rc 0 - "every CUDA name and header the HIP build
  compiles has a mapping, no inline PTX, no void* arithmetic, and no CUDA-only declaration the HIP build uses"
  (scratch/fix2_hip_compat.log; the `<string>:1` SyntaxWarning is pre-existing/environmental, as in every prior
  round).

No GPU, no engine, no nvidia-smi; no CUDA/HIP test binary run. No test weakened; no expectation changed.

## GPU work left to the manager (not run here, per the no-GPU rule)

1. The engine's CUDA + HIP builds: `binding_selftest.cpp` compiles into `strata_engine`
   (engines/qfn/CMakeLists.txt:1001) and `generate.cpp` carries the load line (:8637-8646, the stderr fprintf at
   :8643) - neither is compiled on this CPU-only box; the fake-compat and Metal syntax checks are proxies, not
   substitutes.
2. The Mac/Metal build: finding 1's fix (efb7defe72) is in and compiles under metal_compat; build, confirm the
   link, and that the load prints `binding CUDA0: copy (...)` on Metal.
3. The on-card load-line smoke: one `binding CUDA<n>: ...` line per device; today `pointer_table` on CUDA/HIP
   Linux, `copy` on Metal/Windows, every reason naming the unmeasured verdict; the self-test must NOT run while
   the table is unmeasured. With the verdicts landed, this is also where the device pin first runs across more
   than one device (and where O3's failure path would show, if it ever fires).
4. P2.5's remap measurement (the card runs of tools/bench/vmm_remap_bench.cu -> REPORT-vmm-remap.md): fill
   `kRemapVerdictTable`'s verdict + date rows (finding 1's resolution, with binding_test.cpp's shipped-table
   checks updated in the same commit), have the bench adopt binding_selftest_core.hpp (finding 2's resolution),
   and merge P2.5 with this branch. Until then no device remaps - the conservative shipped state.

## Commits this run

- No code commits: the review found no new code defects; both FIX-FIRST items are manager acts whose inputs do not
  exist in this worktree (verified above); both nits are marked "no action owed" / "not worth a commit now" by the
  review itself. The only commit is this report.
- (this report) - FIX-REPORT.md, force-added past the shared info/exclude that names it, the house way for
  REPORT-*.md / FIX-REPORT.md.

Rules checked: PERF-7 (ref/SPEC-saguaro.md:219 - untouched this round; the probe + load line keep their
pass-2-reviewed behaviour, and the <= 0.5 % pointer-table A/B remains P2.5/p3-pointer-table's measurement),
D-025, ARCH 5.5/20, Q11/DECISIONS-ken-p3 (cited by the unchanged code's contracts). Conventions: no GPU, no
engine, no nvidia-smi; worktree containment (every path read/written inside; sibling-branch reads are in-repo git
history); relative paths only; no cd / cd ..; temp files + logs under scratch/; only the plan's test modules, one
at a time; named-path commit, no `git add -A`, no stash; no attribution lines.