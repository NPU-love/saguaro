# REVIEW-RESULT - p3-binding-probe, pass 2 (diff edc1808e66..HEAD vs PLAN-p3-binding-probe.md / REPORT-p3-binding-probe.md / FIX-REPORT.md)

VERDICT: FIX-FIRST

Reviewed `git diff edc1808e662446bf343af2cc2e0230237ed56eed..HEAD` (HEAD 1181571a7d; 12 files, +1000/-2: the binding
selection library, the self-test + shared core, the two CPU tests, the CMake targets, the generate.cpp load line, the
job's REPORT, and the review-fix run's commits - efb7defe72 Metal link, 25f07639cf device pin, 1181571a7d
FIX-REPORT). This is the second pass: pass 1 (diff ..de8b9a1c2f) was FIX-FIRST with 6 findings; the fix run fixed
findings 1 and 4 and answered 2, 3, 5, 6 (FIX-REPORT.md). I re-verified every answer against the tree and by a run,
not from the FIX-REPORT's memory.

Re-ran the plan's own test list myself (CPU only, one at a time): `mem_binding_test` PASS (ctest #8),
`gpu_fake_binding_selftest_test` PASS (ctest #83, 10/10 cycles, probe -> pointer_table), `tools/check_hip_compat.py`
PASS (rc 0; the `<string>:1` SyntaxWarning is pre-existing). Plus the Metal compile proof of finding 1's fix,
re-done independently: `g++ -std=c++20 -fsyntax-only -DSAGUARO_GPU_METAL=1` over runtime/mem/src/binding_selftest.cpp
with metal_compat first on the include path - rc 0, no output (scratch/review_metal_syntax.log). No GPU, no engine,
no nvidia-smi; no file outside the worktree touched (the sibling-branch checks are git history, in-worktree).

The verdict is FIX-FIRST on the brief's binding rule alone: PLAN items 1(b) and 2(b) are still not done - the
coder's own FIX-REPORT answers them "NOT FIXABLE HERE" - and a required item missing or deferred is FIX-FIRST
whatever the reason given. Both drivers are upstream-blocked (their inputs do not exist anywhere in the repo, and
producing them needs GPU runs this job may not do), so **no further coder round inside this worktree can close
them; the resolution is a manager act**, spelled out under each finding. There are no new code defects: both fixes
landed are correct, and everything else below passed.

## Findings

### HIGH (carried from pass 1 - still open, manager action; not a new defect)

1. **PLAN item 1(b) is not done: the verdicts were never copied from `REPORT-vmm-remap.md`** ("copy the verdicts
   from REPORT-vmm-remap.md into one table, with its date", PLAN lines 9-10; the job's own deliverable line,
   ref/P3-BREAKDOWN.md:71, names the "compiled per-backend verdict table from REPORT-vmm-remap.md"). The table exists
   (runtime/mem/include/saguaro/mem/binding.hpp:100-111) but every row ships `RemapVerdict::unmeasured` with date
   "pending"/"n/a". I re-verified the FIX-REPORT's blocking claim myself: `REPORT-vmm-remap.md` is absent from the
   tree, from this branch's history, and from the whole repo's history including the sibling branch
   `saguaro/q1-p25-remap-bench` (`git log --all -- REPORT-vmm-remap.md` empty); that branch carries P2.5's *tool*
   (`tools/bench/vmm_remap_bench.cu`, commits 1fb54f73e8..a1934675b9) and its own report states the verdicts report
   "is the card runs' product" with no GPU runs on that branch either (REPORT-p25-remap-bench.md:106-107 via
   `git show`). ref/P3-BREAKDOWN.md:26 (Q1) lists p3-binding-probe as waiting on REPORT-vmm-remap.md. The
   all-`unmeasured` table is the correct conservative stopping point (`choose()` never returns `remap` on an
   unmeasured backend, binding.hpp:145-153; pinned by binding_test.cpp:61-71 and :112-119), and the FIX-REPORT is
   right that inventing verdicts would enable remap on unmeasured hardware. **Resolution (manager):** run P2.5's card
   runs -> REPORT-vmm-remap.md -> fill the `verdict` + `date` rows (binding.hpp:100-111, one row per backend) and
   update `mem_binding_test`'s shipped-table expectations (binding_test.cpp:61-71, :112-119) in the same commit -
   or re-scope the plan to move the fill into its own item. A coder round here cannot do either.

2. **PLAN item 2(b) is not done: "a header both use" - the bench does not adopt the shared core because the bench is
   not in this worktree** (PLAN lines 12-13: "sharing the bench's core (move the shared code into a header both use
   rather than copy it)"). The shared core exists (runtime/mem/include/saguaro/mem/binding_selftest_core.hpp:104,
   `binding_selftest_map_checksum_unmap()`) and the engine's self-test uses it, but `tools/bench/` does not exist in
   this tree (verified: no such directory; the bench lives only on the unmerged sibling branch). "Both use" is
   therefore unachievable here, and merging P2.5's ~1450-line tool into this int-14b-based branch is the manager's
   integration call (ref/P3-BREAKDOWN.md:26 says the two are meant to meet at P2.5's finish). The FIX-REPORT's
   answer is sound and the adoption point is ready: at P2.5's merge, the bench's own self-test loop is replaced by a
   call to binding_selftest_map_checksum_unmap(), inheriting finding 4's device pin for free. **Resolution
   (manager):** merge P2.5 and have the bench adopt the header (or re-scope). Not closable by a coder round here.

### Verified fixed (pass 1 findings 1 and 4 - re-checked against the tree and by a run)

- **Finding 1 (HIGH, the Metal link) - FIXED, efb7defe72, verified.** `engines/qfn/metal/CMakeLists.txt:141-142` adds
  runtime/mem/src/binding_selftest.cpp to `strata_metal_host`, the archive that also holds `${S}/core/vmm.cpp`
  (metal/CMakeLists.txt:117), so the probe's VMM-stub calls resolve within one archive; the `strata` executable
  (metal/CMakeLists.txt:159-160) links it; the include paths and `SAGUARO_GPU_METAL=1` reach the new TU through
  `strata_gpu_metal`'s PUBLIC export (metal/CMakeLists.txt:76-80) which `strata_metal_host` links (line 147). On
  Metal the probe answers `copy` via vmm.cpp's no-VMM stubs (engines/qfn/src/core/vmm.cpp:461-463,
  `vmm_available -> false`), so pass 1's complaint that the REPORT's Metal claim was unachievable is resolved.
  I re-ran the compile proof myself (above): the exact TU compiles clean under `-DSAGUARO_GPU_METAL=1` with
  metal_compat first, rc 0; every cudaX name it uses is in engines/qfn/metal/include/metal_compat/cuda_runtime.h
  (cudaSuccess:29, cudaMemcpyHostToDevice:36, cudaMemcpyDeviceToHost:37, cudaGetDevice:68, cudaSetDevice:69,
  cudaDeviceSynchronize:71, cudaMemcpy:122 - line numbers re-verified). The Mac build/link itself stays the
  manager's (macOS-only).
- **Finding 4 (nit, the self-test's device) - FIXED, 25f07639cf, verified.** `binding_selftest_core.hpp:110-123`:
  for `dev >= 0` the current device is saved (`cudaGetDevice`), pinned to the window's (`cudaSetDevice(dev)`) for
  the reserve + cycle loop, and restored on every exit path via a local `DeviceGuard` destructor; `dev < 0`
  unchanged. All three compat layers provide the names (fake: src/gpu/fake/compat/cuda_runtime.h:71-72; HIP:
  include/maya/hip_compat/cuda_runtime.h:132/182 -> hipGetDevice/hipSetDevice; Metal:
  engines/qfn/metal/include/metal_compat/cuda_runtime.h:68-69 - all re-verified), so CUDA, HIP, Metal and gpu::fake
  all compile the header unchanged. `gpu_fake_binding_selftest_test` re-run PASS exercises the save path; the
  set/restore branch (cur != dev) is card-side and lands with the manager's on-card smoke once the verdicts do.
  Landing it now rather than "when the verdicts land" changes no behaviour with the feature dormant (the table is
  all-unmeasured, so the self-test never runs) - correct per the brief's feature-OFF rule.

### NIT / observation (no action owed)

3. **O1 - the device pin's failure path proceeds unpinned** (binding_selftest_core.hpp:117-123): if `cudaGetDevice`
   or `cudaSetDevice(dev)` fails, `dg.held` stays false and the cycle loop still runs - `cudaMemcpy` then targets the
   wrong current device against a window reserved on `dev`, which fails the self-test (a conservative binding
   fallback), so the failure mode is safe. A future touch could fail fast with a "could not pin device N" reason
   instead of leaning on the cudaMemcpy error. Dormant until the verdicts land; not worth a commit now.
4. **O2 - process note for the manager:** the plan was dispatched on a base where its own binding dependency
   (P2.5's REPORT-vmm-remap.md, ref/P3-BREAKDOWN.md:26 Q1) could not be satisfied, so the job necessarily ships
   finding 1's open half. The coder's conservative structure is the right stopgap; the sequencing note is for the
   next plan of this shape (run P2.5 first, or split the verdict fill into its own item).

### Pass 1 findings 5 and 6 - answers confirmed, no action

- Finding 5: confirmed - `~VmmRange()` releases on every exit path (engines/qfn/include/strata/core/vmm.hpp:52), so
  a mid-cycle self-test failure leaves nothing mapped. No leak.
- Finding 6: confirmed - tools/check_hip_compat.py's scans are src/-scoped by design; the new code's CUDA names were
  hand-verified mapped in all three compat layers (line numbers above and in the job's REPORT), and the tool passes
  re-run (rc 0).

## Checks that passed

- `choose()` encodes ARCH 5.5's three conditions and Q11's matrix exactly (binding.hpp:130-165); every branch is
  pinned by runtime/mem/tests/binding_test.cpp - re-run: PASS (67 checks), including the degenerate Metal-claims-VMM
  and Windows-measured corners (binding_test.cpp:100-110).
- The self-test really exercises the change: runtime/mem/tests/binding_selftest_fake_test.cpp compiles the engine's
  own runtime/mem/src/binding_selftest.cpp + vmm.cpp against the fake's compat shim and runs the 10-iteration
  loop twice on the fake's VMM - re-run: PASS (10/10 cycles, probe -> pointer_table with the unmeasured verdict).
- Feature-OFF behaviour: nothing consumes the chosen binding ("nothing uses the result yet" holds); with the table
  all-`unmeasured` nothing remaps and the self-test stays dormant; `binding_probe`'s fact-gathering is read-only
  (`vmm_available` queries a device attribute - vmm.cpp:132/:343/:461). The only behaviour change at load is the one
  stderr line the plan requires (generate.cpp:8637-8646).
- Locks/threads: no locks taken, no nested acquire, no new threads; the probe runs once per device on the load
  thread, before READY.
- stdout: the line goes to stderr (generate.cpp:8643, `std::fprintf(stderr, ...)`) beside the existing load lines;
  no stdout protocol line is touched - no interleaving risk.
- Generated files: `serve/qfn_engine.py`, `serve/server.py`, `tools/saguaro/extract_qfn_engine.py` - 0-line diff
  (verified); no extraction step applies.
- No test weakened; nothing changed from "answered" to "refused/fails" - every test file in the diff is new; no
  pre-existing test is touched (the 12-file diff list checked). No paths outside the repo, no secrets, no new
  `SAGUARO_*` env read in the added code.
- Commits: one per numbered step (2eba1e8b7a step 1, f8407d94f3 step 2, dd423717c1 step 3), the report
  (de8b9a1c2f), then the fix run's one-commit-per-fix (efb7defe72, 25f07639cf) + FIX-REPORT (1181571a7d); named
  paths only; no attribution trailers (`git log --format=%B edc1808e66..HEAD` grepped clean).

## Plan conformance

| # | PLAN requirement | status |
|---|---|---|
| 1a | `binding.hpp`: `enum class Binding { remap, pointer_table, copy }` + `choose()` - remap only if VMM + compiled verdict + self-test, else pointer_table where the backend has it, else copy | done - 2eba1e8b7a (runtime/mem/include/saguaro/mem/binding.hpp:29-165) |
| 1b | verdict table: "copy the verdicts from REPORT-vmm-remap.md into one table, with its date" | missing - the source report exists nowhere in the repo (verified, incl. sibling branches); the table ships all-`unmeasured` (binding.hpp:100-111); manager act: P2.5's card runs -> fill verdict+date rows + update binding_test.cpp's shipped-table checks in the same commit (finding 1) |
| 2a | `binding_selftest.cpp`: the 10-iteration map / graph-replay-checksum / unmap test | done - f8407d94f3 (runtime/mem/src/binding_selftest.cpp + binding_selftest_core.hpp; graph replay degrades to read-back off-card, disclosed in the REPORT; the on-card captured-graph replay + D-025 stall check are ARCH 20 items 2/3/5a, the manager's) |
| 2b | "sharing the bench's core (move the shared code into a header both use rather than copy it)" | missing (deferred) - tools/bench/vmm_remap_bench.cu is not in this worktree (sibling branch only), so "both use" cannot be completed here; the shared core exists for the adoption (binding_selftest_core.hpp:104); manager act at P2.5's merge (finding 2) |
| 3a | call the probe once per device at QFN load; one line `binding CUDA<n>: ... (why)` | done - dd423717c1 (generate.cpp:8637-8646) for CUDA/HIP; the Metal link gap of pass 1 fixed by efb7defe72 (verified by compile, above) |
| 3b | tests: `choose()` truth table on CPU; the self-test runs on gpu::fake | done - runtime/mem/tests/binding_test.cpp + binding_selftest_fake_test.cpp (CMakeLists.txt:327-333, :2274-2287); both re-run here, PASS |
| 4 | "Run ONLY: the new tests, tools/check_hip_compat.py" | done - the REPORT ran exactly those; I re-ran all three myself, all PASS (plus syntax-only compile checks, not test modules) |
| 5 | REPORT with "Rules checked" (PERF-7, D-025) + the GPU smoke left to the manager (CB1) | done - de8b9a1c2f (REPORT lines 101-138) + FIX-REPORT 1181571a7d (every pass-1 finding answered) |

No PLAN-UPDATE or RCA names binding constraints for this job (none in the tree; the plan's refs are SPEC/ARCH/
DECISIONS/BREAKDOWN entries, all present under ref/ except REPORT-vmm-remap.md - finding 1).

## Rules checked

Rules checked: PERF-7

(PERF-7 is the SPEC rule this change implements - ref/SPEC-saguaro.md:219: the load-time probe picks the binding per
device, remap where VMM + the self-test pass, pointer tables otherwise; its <= 0.5 % pointer-table A/B is
P2.5/p3-pointer-table's measurement, correctly out of this job. The change also cites D-025, ARCH 5.5/20 and
Q11/ref/DECISIONS-ken-p3.md:7 - DECISIONS/ARCH entries, not SPEC rule ids. The brief's `plans/arch-next/SPEC-saguaro.md`
path does not exist in this tree; the spec lives at ref/SPEC-saguaro.md and tools/review_lint.py exists - this review
is formatted to pass it: verdict line first, Plan conformance table, rules-checked line.)

## GPU work left to the manager (not run here, per the no-GPU rule)

1. The engine's CUDA + HIP builds: `binding_selftest.cpp` now compiles into `strata_engine`
   (engines/qfn/CMakeLists.txt:1001) and `generate.cpp` carries the load line - neither is compiled on this
   CPU-only box; the fake-compat and Metal syntax checks are proxies, not substitutes.
2. The Mac/Metal build: finding 1's fix is in (efb7defe72) and compiles under metal_compat here; build and confirm
   the link and that the load prints `binding CUDA0: copy (...)` on Metal.
3. The on-card load-line smoke: one `binding CUDA<n>: ...` line per device; today `pointer_table` on CUDA/HIP Linux,
   `copy` on Metal/Windows, every reason naming the unmeasured verdict; the self-test must NOT run while the table
   is unmeasured. With the verdicts landed, this is also where finding 4's device pin first runs across more than
   one device (and where observation 3's failure path would show, if it ever fires).
4. P2.5's remap measurement (the card runs of tools/bench/vmm_remap_bench.cu -> REPORT-vmm-remap.md): fill
   `kRemapVerdictTable`'s verdict + date rows (finding 1's resolution, with binding_test.cpp's shipped-table checks
   updated in the same commit), have the bench adopt `binding_selftest_core.hpp` (finding 2's resolution), and merge
   P2.5 with this branch. Until then no device remaps - the conservative shipped state.