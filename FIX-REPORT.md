# FIX-REPORT - p3-binding-probe, review pass 3 fixes (REVIEW-RESULT.md, verdict FIX-FIRST)

Scope: every finding of REVIEW-RESULT.md (the independent re-review, diff edc1808e66..75160068e5 at HEAD
802f3af06b), each answered finding -> what changed or why not. This report supersedes the pass-2 fix run's
FIX-REPORT (75160068e5), whose answers the pass-3 review re-verified and confirmed ("the code itself is correct -
I found no new defects"). **One code commit this round** (the nit, e09924f3dd): the two FIX-FIRST items are the
brief's binding plan-conformance rule applied to PLAN items 1(b)/2(b), and both are blocked by the same upstream
dependency - P2.5, whose outputs (`REPORT-vmm-remap.md`, `tools/bench/vmm_remap_bench.cu`) exist nowhere in this
repo and which need GPU card runs this CPU-only job may not do; the review scopes both to manager acts ("no further
coder round inside this worktree can close them"). Every blocking claim was re-verified independently below (tree +
git history, not the prior report's memory). The nit - which the review marks "no action owed" and defers as
"untestable on the fake" - was fixed anyway because it is cheap and, as verified below, the fake's device handling
makes its set-device failure path CPU-testable after all. CPU only throughout: no GPU binary run, no engine, no
nvidia-smi; every path inside the worktree (the sibling-branch reads are in-repo git history); temp files + logs
under scratch/; only the plan's test modules, one at a time; no sub-agents, no questions asked; serve/qfn_engine.py
untouched (nothing changed under it, so no extraction applies).

## Finding 1 (HIGH) - PLAN item 1(b): the verdicts were never copied from REPORT-vmm-remap.md

**No change - the data to copy does not exist anywhere in the repo, and producing it needs GPU runs this job may
not do. The resolution is a manager act; re-verified independently this round:**

- `git log --all --oneline -- REPORT-vmm-remap.md` -> 0 commits: the report is absent from this branch, from every
  branch, and from the whole repo's history (including the sibling `saguaro/q1-p25-remap-bench`).
- Tree globs `**/*vmm*remap*` and `**/vmm_remap*` -> no files (the top-level `bench/` directory is other jobs'
  bench scripts/results, not P2.5's; `git ls-tree HEAD tools/bench` -> empty).
- ref/P3-BREAKDOWN.md:26 (Q1): p3-binding-probe waits on `REPORT-vmm-remap.md`; :71 names this job's deliverable as
  the "compiled per-backend verdict table from REPORT-vmm-remap.md" with Deps = P2.5 (Q1). The sibling branch's own
  history confirms the verdicts are the card runs' product (its fix commits land tool fixes; no card runs happened
  there either).

**Why the table is not changed anyway.** `kRemapVerdictTable` (runtime/mem/include/saguaro/mem/binding.hpp:100-111)
ships every row `RemapVerdict::unmeasured` with date "pending"/"n/a" - the conservative stopping point the review
endorses: `choose()` never returns remap on an unmeasured backend (binding.hpp:145-153), pinned by
runtime/mem/tests/binding_test.cpp:61-71 + :112-119. Filling the verdict + date rows with anything would be
inventing measurements: `ok` would enable remap on hardware where nothing was measured - exactly the state the
all-unmeasured table exists to prevent. The table's own comments (binding.hpp:79-83, :98-99) already name it the
single place P2.5's verdicts + dates go, so the fill is a self-documenting one-row-per-backend edit.

**What the manager does (the review's resolution, unchanged):** run P2.5's card runs -> REPORT-vmm-remap.md -> fill
the `verdict` + `date` rows (binding.hpp:100-111, one row per backend) and update `mem_binding_test`'s
shipped-table expectations (binding_test.cpp:61-71, :112-119 - its checks loop over the table and pin today's
all-unmeasured state) in the same commit - or re-scope the plan to move the fill into its own item. Until then the
shipped state is correct: nothing remaps, the self-test stays dormant, every load line names the unmeasured verdict.

## Finding 2 (HIGH) - PLAN item 2(b): "a header both use" - the bench does not adopt the shared core

**No change - the bench is not in this worktree, so "both use" is unachievable here; merging P2.5's tool into this
int-14b-based branch is the manager's integration call (the review: "Not closable by a coder round here").
Re-verified independently this round:**

- `git ls-tree HEAD tools/bench` -> empty; `tools/bench/` does not exist in this tree. The bench
  (tools/bench/vmm_remap_bench.cu) exists only on the unmerged sibling branch `saguaro/q1-p25-remap-bench` (the
  branch is present in this repo's refs; its tip carries the bench's own fix commits).
- ref/P3-BREAKDOWN.md:26 (Q1) says the two are meant to meet at P2.5's finish.

**What is done for it (unchanged, re-confirmed in the tree).** The shared core exists and is the single
implementation the engine's self-test uses: binding_selftest_core.hpp:104
`binding_selftest_map_checksum_unmap()`, whose header comment (:1-5) names the bench as the intended second
consumer ("this header holds that code so the bench (P2.5) and the engine's self-test share it instead of copying
it"). The adoption point is ready.

**What the manager does (the review's resolution):** at P2.5's merge, replace the bench's own self-test loop with a
call to `binding_selftest_map_checksum_unmap()` - the bench then inherits the device pin (25f07639cf, which lives
in the shared core, now with this round's fail-fast guard) for free - or re-scope. No commit inside this worktree
can complete either half.

## Finding 3 (NIT) - the device pin's failure path proceeds unpinned: FIXED this round, e09924f3dd

The review marks it "no action owed" and "not worth a commit now", deferring it on three grounds - untestable on
the fake, dormant, first observable in the manager's multi-device on-card smoke. The first ground does not hold,
and the brief for this run says to fix the cheap nits, so it is fixed now:

- **Testable on the fake after all.** The fake's `set_device` refuses any index `< 0 || >= device_count`
  (src/gpu/fake/gpu_fake.cpp:208-213), and the fake test's shape is one device - so `binding_selftest_run(1)` is
  an unpinnable device the existing CPU test can drive. (The prior round's note "the fake's get/set device fail
  only on invalid input" is right about `get_device` - it fails only on a null pointer the core never passes - but
  `set_device` fails on exactly the invalid input a test can supply.)
- **What changed** (runtime/mem/include/saguaro/mem/binding_selftest_core.hpp, `binding_selftest_map_checksum_unmap`):
  for `dev >= 0`, a `cudaGetDevice` failure or a failed `cudaSetDevice(dev)` now returns false immediately with a
  reason naming the pin ("could not read the current device, so the self-test cannot be pinned" / "could not pin
  the self-test to device N"), instead of `dg.held` staying false and the cycle loop running unpinned. The
  successful-pin and `cur == dev` paths, and `dev < 0` ("the current device"), are unchanged; the `DeviceGuard`
  restore-on-exit is unchanged.
- **Why fail-fast is more than diagnostics.** Proceeding unpinned is not only a worse `cudaMemcpy` error: on a real
  multi-GPU card a peer-access copy against a window reserved on `dev` could succeed from the wrong current device
  and "pass" the checksum - a false self-test pass for a device whose local path was never exercised. The cycles
  now run only with the pin held or with `dev < 0`. Failing is the conservative direction either way: `choose()`
  never returns remap on a failed self-test (binding.hpp:155-162), so the device answers pointer_table/copy.
- **The test** (runtime/mem/tests/binding_selftest_fake_test.cpp, the plan's named module): `binding_selftest_run(1)`
  on the one-device fake must fail, run 0 cycles, carry a reason naming the pin and device 1, and leave the fake's
  current device at 0 (via `maya::gpu::fake::get_device`). The `cudaGetDevice`-failure half rides the same guard
  and stays untestable on CPU (needs a driver fault); it is the same conservative fail-fast.
- **Dormant, so nothing else moves.** `binding_probe` runs the self-test only where VMM + verdict ok
  (runtime/mem/src/binding_selftest.cpp:41-44) and the table is all-unmeasured, so the pin never executes at load
  today; feature-OFF behaviour is unchanged. No new CUDA names (std::to_string + string ops only), so
  tools/check_hip_compat.py still passes and the TU still compiles under metal_compat.

The review's "first observable in the manager's multi-device on-card smoke" remains true for the real-hardware
shape of the path (multiple genuine devices); what lands now is the guard plus its CPU-pinned failure case, so the
smoke confirms a behaviour the tree already guarantees rather than discovering one.

## Finding 4 (observation) - process note for the manager: acknowledged, no action

The review's sequencing note (the plan was dispatched on a base where its own binding dependency - P2.5's
REPORT-vmm-remap.md, ref/P3-BREAKDOWN.md:26 Q1 - could not be satisfied, so the job necessarily ships finding 1's
open half; "run P2.5 first, or split the verdict fill into its own item") is a manager-facing process observation,
not a code finding: nothing in the tree to change. Recorded here for the next plan of this shape.

## Verified-fixed items - confirmed by the review, nothing further owed

- **The Metal link - efb7defe72, verified by the review** (binding_selftest.cpp joins `strata_metal_host` beside
  vmm.cpp, engines/qfn/metal/CMakeLists.txt:141-142; the probe answers `copy` on Metal via vmm.cpp's no-VMM stubs).
  The Mac build/link stays the manager's. This round's header change adds no name metal_compat lacks, and the exact
  TU re-passes the syntax-only proxy below.
- **The self-test's device pin - 25f07639cf, verified by the review** (DeviceGuard saves/pins/restores,
  binding_selftest_core.hpp:110-123 at the time). This round's fix builds on it: the same guard now fails fast
  when the pin cannot be taken.

## Tests re-run (the plan's list only, one at a time, all CPU)

- `ninja -C scratch/build mem_binding_test gpu_fake_binding_selftest_test`: rc 0 (the changed core header + test
  rebuilt; mem_binding_test needed no rebuild - it includes only binding.hpp).
- `ctest --test-dir scratch/build -R '^mem_binding_test$'`: PASS - test #8 (0.08 s).
- `ctest --test-dir scratch/build -R '^gpu_fake_binding_selftest_test$'`: PASS - test #83 (1.15 s), output:
  "self-test 10/10 on gpu::fake; unpinnable device fails fast; probe -> pointer_table, verdict unmeasured" - the
  new pin-failure case included.
- `/opt/llm/saguaro/.venv/bin/python tools/check_hip_compat.py`: rc 0 - "every CUDA name and header the HIP build
  compiles has a mapping, no inline PTX, no void* arithmetic, and no CUDA-only declaration the HIP build uses"
  (scratch/fix3_hip_compat.log; the `<string>:1` SyntaxWarning is pre-existing/environmental, as in every prior
  round). The change adds no CUDA name to scan.
- Metal proxy (the changed header compiles into the Metal tree): `g++ -std=c++20 -fsyntax-only
  -DSAGUARO_GPU_METAL=1` over runtime/mem/src/binding_selftest.cpp with metal_compat first on the include path:
  rc 0 (scratch/fix3_metal_syntax.log). A syntax proxy, not the Mac build - that stays the manager's.

No GPU, no engine, no nvidia-smi; no CUDA/HIP test binary run. No test weakened; no expectation changed (the new
case is additive inside the plan's named module).

## GPU work left to the manager (not run here, per the no-GPU rule)

1. The engine's CUDA + HIP builds: `binding_selftest.cpp` compiles into `strata_engine`
   (engines/qfn/CMakeLists.txt:1001) and `generate.cpp` carries the load line (:8637-8646, the stderr fprintf at
   :8643) - neither is compiled on this CPU-only box, now with the changed shared core; the fake-compat and Metal
   syntax checks are proxies, not substitutes.
2. The Mac/Metal build: the link fix (efb7defe72) is in and the changed TU still passes the metal_compat syntax
   proxy; build, confirm the link, and that the load prints `binding CUDA0: copy (...)` on Metal.
3. The on-card load-line smoke: one `binding CUDA<n>: ...` line per device; today `pointer_table` on CUDA/HIP
   Linux, `copy` on Metal/Windows, every reason naming the unmeasured verdict; the self-test must NOT run while
   the table is unmeasured. With the verdicts landed, this is also where the device pin first runs across more
   than one device - and where finding 3's fail-fast reason ("could not pin the self-test to device N") would show
   on real hardware if a pin ever fails there (the CPU test now pins the guard's behaviour; the smoke confirms it
   on cards).
4. P2.5's remap measurement (the card runs of tools/bench/vmm_remap_bench.cu -> REPORT-vmm-remap.md): fill
   `kRemapVerdictTable`'s verdict + date rows (finding 1's resolution, with binding_test.cpp's shipped-table
   checks updated in the same commit), have the bench adopt binding_selftest_core.hpp (finding 2's resolution -
   it inherits the pin and this round's fail-fast guard for free), and merge P2.5 with this branch. Until then no
   device remaps - the conservative shipped state.

## Commits this run

- e09924f3dd - the nit fix: the self-test's device pin fails fast when it cannot be taken (shared core) + the
  CPU-pinned failure case in the plan's named fake test (2 files, +44/-3; named paths, no `git add -A`).
- (this report) - FIX-REPORT.md (tracked since the pass-2 round; a plain `git add` - no exclude applies any more).

Rules checked: PERF-7 (ref/SPEC-saguaro.md:219 - the probe + load line keep their reviewed behaviour; the nit fix
only sharpens a dormant failure path, and the <= 0.5 % pointer-table A/B remains P2.5/p3-pointer-table's
measurement), D-025, ARCH 5.5/20, Q11/DECISIONS-ken-p3 (cited by the code's contracts). Conventions: no GPU, no
engine, no nvidia-smi; worktree containment (every path read/written inside; sibling-branch reads are in-repo git
history); relative paths only; no cd / cd ..; no git stash; temp files + logs under scratch/; only the plan's test
modules, one at a time; named-path commits, no `git add -A`; no sub-agents; no questions asked; no attribution
lines.