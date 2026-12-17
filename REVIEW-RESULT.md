# REVIEW-RESULT - p3-binding-probe (diff edc1808e66..HEAD vs PLAN-p3-binding-probe.md / REPORT-p3-binding-probe.md)

VERDICT: FIX-FIRST

I reviewed `git diff edc1808e662446bf343af2cc2e0230237ed56eed..HEAD` (HEAD `5dbd078bc9`; 13 files, +1225/-2) —
the K/V binding-selection library, the 10-iteration remap self-test on a shared core, the two CPU tests, the CMake
targets, the `generate.cpp` per-device load line, the job's REPORT, and the three review-fix rounds' commits —
against `PLAN-p3-binding-probe.md` and `REPORT-p3-binding-probe.md`. This is an independent re-review: I re-verified
every blocking claim against the tree and the git history myself (not from the prior rounds' FIX-REPORTs), re-ran the
plan's own test list CPU-only one at a time, re-did both compile proxies, and checked the feature-OFF,
lock/thread/stdout, generated-file and no-secret rules. The code is correct — I found no new defect — and the two
earlier fixes plus this round's fail-fast fix are all verified against the tree and by a run.

The verdict is FIX-FIRST on the brief's binding plan-conformance rule alone: **two of the PLAN's required items are
still not done**, and the brief says a required item missing or deferred is FIX-FIRST *whatever the reason given*.
Both are blocked by the same upstream dependency — **P2.5** — whose outputs (`REPORT-vmm-remap.md`,
`tools/bench/vmm_remap_bench.cu`) exist nowhere in this repo and which need GPU card runs this CPU-only job may not
do (ref/P3-BREAKDOWN.md:26 Q1 lists this job as *waiting on* `REPORT-vmm-remap.md`; the job's own Deps column,
ref/P3-BREAKDOWN.md:71, says "**P2.5** (Q1)"). So no further coder round inside this worktree can close them; **the
resolution is a manager act**, spelled out under each finding. The feature is dormant (nothing consumes the chosen
binding and the all-`unmeasured` verdict table never remaps), so this is a sequencing/dependency stop, not a code
defect — but the brief's rule admits no merge verdict while a required item is open.

## Findings

### HIGH (PLAN items not done — manager action; not new code defects)

1. **PLAN item 1(b) is not done: the verdicts were never copied from `REPORT-vmm-remap.md`.** PLAN lines 9-10
   require the compiled verdict table to "copy the verdicts from REPORT-vmm-remap.md into one table, with its date";
   ref/P3-BREAKDOWN.md:71 names this job's deliverable as the "compiled per-backend verdict table from
   REPORT-vmm-remap.md". The table exists (runtime/mem/include/saguaro/mem/binding.hpp:100-111) but every row ships
   `RemapVerdict::unmeasured` with date "pending"/"n/a". I re-verified the blocking claim myself:
   `git log --all --oneline -- '*REPORT-vmm-remap*'` is empty (absent from this branch, every branch, and the whole
   repo's history), and no tree path matches it. The all-`unmeasured` table is the correct conservative stopping
   point — `choose()` never returns `remap` on an unmeasured backend (binding.hpp:145-153), pinned by
   runtime/mem/tests/binding_test.cpp:61-71 and :112-119 — and the FIX-REPORT is right that inventing verdicts would
   enable remap on hardware where nothing was measured. **Resolution (manager):** run P2.5's card runs →
   `REPORT-vmm-remap.md` → fill the `verdict` + `date` rows (binding.hpp:100-111, one row per backend) and update
   `mem_binding_test`'s shipped-table expectations (binding_test.cpp:61-71, :112-119) in the same commit — or re-scope
   the plan to move the fill into its own item. A coder round here cannot do either.

2. **PLAN item 2(b) is not done: "a header both use" — the bench does not adopt the shared core because the bench
   is not in this worktree.** PLAN lines 12-13 require the self-test to share "the bench's core (move the shared code
   into a header both use rather than copy it)". The shared core exists
   (runtime/mem/include/saguaro/mem/binding_selftest_core.hpp:109, `binding_selftest_map_checksum_unmap()`) and the
   engine's self-test uses it, but `tools/bench/` does not exist in this tree (`git ls-tree HEAD tools/` shows no
   `bench` entry; the bench lives only on the unmerged sibling branch `saguaro/q1-p25-remap-bench`, whose commits
   1fb54f73e8..a1934675b9 carry `tools/bench/vmm_remap_bench.cu`). "Both use" is therefore unachievable here, and
   merging P2.5's tool into this int-14b-based branch is the manager's integration call (ref/P3-BREAKDOWN.md:26 says
   the two are meant to meet at P2.5's finish; :196 confirms the report + bench are "P2.5's worktree"). The adoption
   point is ready: at P2.5's merge the bench's own loop is replaced by a call to
   `binding_selftest_map_checksum_unmap()`, inheriting the device pin + this round's fail-fast guard for free.
   **Resolution (manager):** merge P2.5 and have the bench adopt the header — or re-scope. Not closable by a coder
   round here.

### Observation (process note for the manager)

3. **The plan was dispatched on a base where its own binding dependency could not be satisfied.** P2.5 had not
   started (ref/P3-BREAKDOWN.md:26 Q1), so `REPORT-vmm-remap.md` and the bench did not exist; the job necessarily
   ships finding 1's open half. The coder's conservative structure (all-`unmeasured` table, dormant self-test, shared
   core ready for adoption) is the right stopgap. Sequencing note for the next plan of this shape: run P2.5 first, or
   split the verdict fill into its own item.

### Verified fixed (the three fix-round commits, re-checked against the tree and by a run)

- **The Metal link — `efb7defe72`, verified.** `engines/qfn/metal/CMakeLists.txt:141-142` adds
  `runtime/mem/src/binding_selftest.cpp` to `strata_metal_host`, the archive that also holds `${S}/core/vmm.cpp`, so
  the probe's VMM-stub calls resolve within one archive; the `strata` executable links it. On Metal the probe answers
  `copy` via vmm.cpp's no-VMM stubs (engines/qfn/src/core/vmm.cpp:461-463, `vmm_available -> false`), so the
  REPORT's Metal claim is achievable. I re-did the compile proof independently: the changed TU compiles clean under
  `g++ -std=c++20 -fsyntax-only -DSAGUARO_GPU_METAL=1` with metal_compat first on the include path (rc 0,
  scratch/review4_metal_syntax.log). (The Mac build/link itself is macOS-only and stays the manager's.)
- **The self-test's device pin — `25f07639cf`, verified.** binding_selftest_core.hpp:115-136: for `dev >= 0` the
  current device is saved (`cudaGetDevice`), pinned to the window's (`cudaSetDevice(dev)`) for the reserve + cycle
  loop, and restored on every exit path via the local `DeviceGuard` destructor; `dev < 0` unchanged. All three
  compat layers provide the names, so CUDA, HIP, Metal and gpu::fake all compile the header unchanged (fake
  src/gpu/fake/compat/cuda_runtime.h:71-72; hip include/maya/hip_compat/cuda_runtime.h:132/:182; metal
  engines/qfn/metal/include/metal_compat/cuda_runtime.h:68-69 — line numbers re-verified).
- **The pin's fail-fast — `e09924f3dd` (this round's fix), verified.** binding_selftest_core.hpp:122-136: when
  `cudaGetDevice` or `cudaSetDevice(dev)` fails for `dev >= 0`, the probe now returns false with a naming reason
  *before* any cycle runs, instead of proceeding unpinned (the prior nit: an unpinned cycle's `cudaMemcpy` could, on a
  real multi-GPU card with peer access, "pass" the checksum against the wrong current device — a false self-test
  pass). The CPU test pins it: the fake has one device and its `set_device` refuses any index ≥ device_count
  (src/gpu/fake/gpu_fake.cpp:208-213), so `binding_selftest_run(1)` drives the failure path on CPU — it fails, runs 0
  cycles, its reason names the pin and device 1, and the fake's current device is left at 0
  (runtime/mem/tests/binding_selftest_fake_test.cpp:52-70). I re-ran it: PASS. `dev < 0`, `cur == dev` and the
  successful-pin paths are unchanged; the guard is dormant while the table is all-`unmeasured`, so no feature-OFF
  behaviour changes.

## Checks that passed

- `choose()` encodes ARCH 5.5's three conditions and Q11's matrix exactly (binding.hpp:130-165); every branch is
  pinned by runtime/mem/tests/binding_test.cpp — re-run: **PASS** (67 checks; scratch/review4_binding_test.log),
  including the degenerate Metal-claims-VMM and Windows-measured corners (binding_test.cpp:100-110).
  `has_pointer_table_path` gives `pointer_table` to CUDA/HIP on Linux and `copy` to Metal/Windows per Q11
  (ref/P3-BREAKDOWN.md:36).
- The self-test really exercises the change: runtime/mem/tests/binding_selftest_fake_test.cpp compiles the engine's
  own runtime/mem/src/binding_selftest.cpp + vmm.cpp against the fake's compat shim and runs the 10-iteration loop
  twice on the fake's VMM, plus the pin's failure path — re-run: **PASS** (10/10 cycles, unpinnable device fails
  fast, probe → `pointer_table` with the unmeasured verdict; scratch/review4_selftest.log). No leak on a mid-cycle
  failure: `~VmmRange()` calls `release()`, which unmaps + frees every chunk (engines/qfn/include/strata/core/vmm.hpp:52).
- **Feature-OFF behaviour unchanged.** Nothing consumes the chosen binding (generate.cpp:8638-8646 only prints to
  stderr); with the table all-`unmeasured` nothing remaps and the self-test stays dormant
  (binding_selftest.cpp:40-44 runs it only where VMM + verdict `ok`); `binding_probe`'s fact-gathering is read-only
  (`vmm_available` → `dev_info` queries a device attribute under `std::call_once` and caches it in the existing
  per-device slot, vmm.cpp:92-132 — no new state, no allocation). The only behaviour change at load is the one stderr
  line the plan requires (generate.cpp:8643).
- **Locks/threads/stdout:** no locks taken, no nested acquire, no new threads; the probe runs once per device on the
  load thread before READY. The line goes to **stderr** (generate.cpp:8643) beside the existing load lines — no
  stdout protocol line is touched, so no interleaving risk (D-006).
- **Generated files:** `serve/qfn_engine.py`, `serve/server.py`, `tools/saguaro/extract_qfn_engine.py` — **0-line
  diff** (verified with `git diff --stat`); no extraction step applies.
- **No test weakened; nothing changed from "answered" to "refused/fails"** — every test file in the diff is new
  (`git diff --name-status` shows only additions under runtime/mem/tests/); no pre-existing test is touched. No
  paths outside the repo in code (the only absolute paths in the diff are in the report prose, documenting the
  allowed `.venv/bin/python` and the containment convention), no secrets, no new `SAGUARO_*` env read in the added
  code (the settings come from the compiled table).
- **Commits:** one per numbered step (`2eba1e8b7a` step 1, `f8407d94f3` step 2, `dd423717c1` step 3), the report
  (`de8b9a1c2f`), then the fix rounds' one-commit-per-fix (`efb7defe72`, `25f07639cf`, `e09924f3dd`) + FIX-REPORTs;
  named paths only (never `git add -A`); no attribution trailers (`git log --format=%B edc1808e66..HEAD` grepped
  clean for Co-Authored-By / Claude-Session / Assisted-by / Signed-off).
- **Compile proxies re-done by me (not test modules):** the Metal syntax check (above, rc 0) and the CUDA-shaped
  `generate.cpp` load-line block against the fake's compat headers (scratch/check_binding_load.cpp, rc 0,
  scratch/review4_cuda_shape.log). `tools/check_hip_compat.py` re-run: **PASS** (rc 0; the `<string>:1` SyntaxWarning
  is pre-existing/environmental — the tool's name scan is `src`/`include`/`tests`-scoped by design,
  check_hip_compat.py, so the new `runtime/mem` + `engines/qfn` CUDA names were hand-verified mapped in
  include/maya/hip_compat/cuda_runtime.h: cudaMemcpy, cudaDeviceSynchronize, cudaGetDevice, cudaSetDevice,
  cudaMemcpyHostToDevice, cudaMemcpyDeviceToHost, cudaSuccess, cudaGetDeviceCount, cudaGetLastError — all present).
  No GPU, no engine, no nvidia-smi.

## Plan conformance

| # | PLAN requirement | status |
|---|---|---|
| 1 | `binding.hpp`: `enum class Binding { remap, pointer_table, copy }` + `choose()` — remap only if VMM + compiled verdict + self-test, else `pointer_table` where the backend has it, else `copy` | done — `2eba1e8b7a` (binding.hpp:29-165) |
| 1b | "copy the verdicts from REPORT-vmm-remap.md into one table, with its date" | **missing** — the source report exists nowhere in the repo (verified, incl. all branches); the table ships all-`unmeasured` (binding.hpp:100-111); manager act: P2.5's card runs → fill verdict+date rows + update binding_test.cpp's shipped-table checks in the same commit (finding 1) |
| 2 | `binding_selftest.cpp`: the 10-iteration map / graph-replay-checksum / unmap test | done — `f8407d94f3` (binding_selftest.cpp + binding_selftest_core.hpp; graph replay degrades to read-back off-card, disclosed in the REPORT; the on-card captured-graph replay + D-025 stall check are ARCH 20 items 2/3/5a, the manager's) |
| 2b | "sharing the bench's core (move the shared code into a header both use rather than copy it)" | **missing (deferred)** — tools/bench/vmm_remap_bench.cu is not in this worktree (sibling branch only), so "both use" cannot be completed here; the shared core exists for the adoption (binding_selftest_core.hpp:109); manager act at P2.5's merge (finding 2) |
| 3 | call the probe once per device at QFN load; one line `binding CUDA<n>: ... (why)`; nothing uses the result yet | done — `dd423717c1` (generate.cpp:8630-8646) for CUDA/HIP; the Metal link gap fixed by `efb7defe72` (verified above) |
| 3-test | tests: `choose()` truth table on CPU; the self-test runs on gpu::fake | done — binding_test.cpp + binding_selftest_fake_test.cpp (CMakeLists.txt:327-333, :2274-2287); both re-run here, PASS |
| run | "Run ONLY: the new tests, tools/check_hip_compat.py" | done — the REPORT ran exactly those; I re-ran all three myself, all PASS (plus the two syntax-only compile checks, not test modules) |
| report | REPORT with "Rules checked" (PERF-7, D-025) + the GPU smoke left to the manager (CB1) | done — `de8b9a1c2f` (REPORT lines 101-138); the fix rounds' FIX-REPORTs answer every prior finding |

No PLAN-UPDATE or RCA names binding constraints for this job (none in the tree; the plan's refs are SPEC/ARCH/
DECISIONS/BREAKDOWN entries, all present under ref/ except `REPORT-vmm-remap.md` — finding 1).

## Rules checked

Rules checked: PERF-7

(PERF-7 is the SPEC rule this change implements — ref/SPEC-saguaro.md:219: a runtime probe at load picks the binding
per device, remap where VMM is supported and the load-time self-test passes, device pointer tables otherwise; its
<= 0.5 % pointer-table A/B is P2.5/p3-pointer-table's measurement, correctly out of this job. The change also cites
D-025, ARCH 5.5/20 and Q11/ref/P3-BREAKDOWN.md:36 — DECISIONS/ARCH entries, not SPEC rule ids. The brief's
`plans/arch-next/SPEC-saguaro.md` path does not exist in this tree; the spec lives at ref/SPEC-saguaro.md and
tools/review_lint.py exists — this review is formatted to pass it: verdict line first, Plan conformance table,
rules-checked line.)

## GPU work left to the manager (not run here, per the no-GPU rule)

1. The engine's CUDA + HIP builds: `binding_selftest.cpp` now compiles into `strata_engine`
   (engines/qfn/CMakeLists.txt:1000-1001) and `generate.cpp` carries the load line — neither is compiled on this
   CPU-only box; the fake-compat and Metal syntax checks are proxies, not substitutes.
2. The Mac/Metal build: the link fix (`efb7defe72`) is in and compiles under metal_compat; build and confirm the
   link and that the load prints `binding CUDA0: copy (...)` on Metal.
3. The on-card load-line smoke: one `binding CUDA<n>: ...` line per device; today `pointer_table` on CUDA/HIP Linux,
   `copy` on Metal/Windows, every reason naming the unmeasured verdict; the self-test must NOT run while the table is
   unmeasured. With the verdicts landed, this is also where the device pin + fail-fast first run across more than one
   device.
4. P2.5's remap measurement (the card runs of tools/bench/vmm_remap_bench.cu → `REPORT-vmm-remap.md`): fill
   `kRemapVerdictTable`'s verdict + date rows (finding 1's resolution, with binding_test.cpp's shipped-table checks
   updated in the same commit), have the bench adopt `binding_selftest_core.hpp` (finding 2's resolution), and merge
   P2.5 with this branch. Until then no device remaps — the conservative shipped state.