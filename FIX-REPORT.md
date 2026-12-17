# FIX-REPORT - p3-binding-probe review fixes (REVIEW-RESULT.md, verdict FIX-FIRST)

Scope: every finding of REVIEW-RESULT.md (diff edc1808e66..de8b9a1c2f). Two fixes committed (one per finding),
four findings answered with reasons. CPU only throughout: no GPU binary run, no engine, no nvidia-smi; every path
inside the worktree (the one repo-history read outside this branch - the sibling `saguaro/q1-p25-remap-bench`
branch - is git history, which the job rules place inside the worktree); temp files under scratch/; only the
plan's test modules run, one at a time; named-path commits, no `git add -A`, no stash, no sub-agents, no
attribution lines; serve/qfn_engine.py untouched (0-line diff - no source changed under it, so no extraction).

## Finding 1 (HIGH) - the Metal build fails to link: FIXED, efb7defe72

**What changed.** `engines/qfn/metal/CMakeLists.txt` adds `runtime/mem/src/binding_selftest.cpp` - the one
translation unit that defines `saguaro::mem::binding_probe`, which the shared host source
`engines/qfn/src/program/generate.cpp` (the Metal `strata` executable's only source) calls unconditionally - to
the `strata_metal_host` archive.

**Why there and not in `strata_gpu_metal`** (where its sibling runtime/mem source `backend_cuda.cpp` lives):
`binding_selftest.cpp` calls `src/core/vmm.cpp`'s symbols (`vmm_available`, the `VmmRange` methods,
`vmm_chunk_free`, `vmm_last_error`), and `vmm.cpp` is compiled into `strata_metal_host`. In the same archive
those resolve with no cross-archive link order to get wrong (`strata_gpu_metal.a` sits after
`strata_metal_host.a` on the `strata` link line). On Metal the probe links against vmm.cpp's no-VMM stubs
(`vmm_available -> false`, the "Metal ... no virtual memory" branch, engines/qfn/src/core/vmm.cpp:457-474), so
it answers `copy` - the REPORT's claim about Metal's behaviour, now actually achievable as the review required.

**Compile proof under Metal's headers** (the Mac build itself is the manager's - macOS-only, needs
METAL_CPP_DIR + a llama.cpp checkout): the exact TU compiles clean under
`g++ -std=c++20 -fsyntax-only -DSAGUARO_GPU_METAL=1` with `engines/qfn/metal/include/metal_compat` first on the
include path (scratch/metal_syntax.log, rc 0). Every cudaX name the TU and its core use is in metal_compat's
`cuda_runtime.h` (cudaMemcpy:122, cudaMemcpyHostToDevice:36, cudaMemcpyDeviceToHost:37, cudaDeviceSynchronize:71,
cudaSuccess:29, cudaGetDevice:68, cudaSetDevice:69). `runtime/mem/include` and `SAGUARO_GPU_METAL=1` reach the
target through `strata_gpu_metal`'s PUBLIC export (the backend_cuda.cpp line), so `binding_backend()` reads
metal and the verdict table's metal/macos row (no VMM on Metal, ARCH 17.1) applies. The TU itself is compiled
and run by `gpu_fake_binding_selftest_test` (re-run: PASS, below).

## Finding 2 (HIGH) - PLAN item 1(b): verdicts never copied from REPORT-vmm-remap.md: NOT FIXABLE HERE - upstream data does not exist

**What I verified myself** (beyond the review's check): `REPORT-vmm-remap.md` is absent from the tree, from this
branch's history, and from the whole repo's history - including the sibling branch `saguaro/q1-p25-remap-bench`
(git history is in-worktree; I read it via `git log --all` / `git show`). That branch carries P2.5's *tool*
(`tools/bench/vmm_remap_bench.cu`, 1fb54f73e8) and its report `REPORT-p25-remap-bench.md`, which states
explicitly that REPORT-vmm-remap.md "is the card runs' product, not" the tool report - the verdicts are the
**unmeasured** output of card runs that have not happened (no GPU on the P2.5 branch either: "No GPU runs
here"). So there is no verdict + date anywhere to copy into `kRemapVerdictTable`
(runtime/mem/include/saguaro/mem/binding.hpp:100-111).

**Why not changed anyway.** Filling the table with anything but `unmeasured` would be inventing measurements:
`ok` would enable `remap` on hardware where nothing was measured - exactly the state the conservative
all-`unmeasured` table exists to prevent (choose() never returns remap on an unmeasured backend). The review
itself scopes the fix: "The fix is the manager's: run/supply P2.5, then fill the table's `verdict` + `date`
rows ... or re-scope the plan." Both halves are outside this worktree: the card runs need GPUs (forbidden here)
and the report must come from them.

**What the manager does when P2.5's card runs land.** Copy each backend/OS verdict + the report's date into the
table's rows (binding.hpp:100-111 - one row per backend, a one-line-per-backend edit) and re-run
`mem_binding_test` (its "shipped-table state: no backend remaps" checks pin today's state and will need the
expected values updated with the real verdicts - that test change belongs to the same commit as the table fill).
Until then the shipped state is correct: nothing remaps, the self-test stays dormant, every device prints its
`pointer_table`/`copy` reason naming the unmeasured verdict.

## Finding 3 (MEDIUM) - PLAN item 2's "a header both use" half-done: NOT FIXABLE HERE - the bench is not in this worktree

**Why not changed.** "Move the shared code into a header both use rather than copy it" needs the bench
(`tools/bench/vmm_remap_bench.cu`) to exist to adopt the header. It does not exist in this worktree's tree -
only on the unmerged sibling branch `saguaro/q1-p25-remap-bench` (1fb54f73e8). Editing a file that is not in
the tree is impossible, and merging P2.5's 1446-line tool + its test + report into this binding-probe branch
would be an integration decision beyond a review-fix job (this branch's base is int-14b; P2.5 lands on its own
schedule - ref/P3-BREAKDOWN.md Q1 lists p3-binding-probe as waiting on REPORT-vmm-remap.md, i.e. the two are
meant to meet at the manager's merge).

**What is done for it.** The shared core exists and is the single implementation the self-test uses
(runtime/mem/include/saguaro/mem/binding_selftest_core.hpp - `binding_selftest_map_checksum_unmap()`), created
for exactly this adoption rather than copied from the bench. When the bench lands, adoption is replacing the
bench's own self-test loop with the header's call; finding 4's device pin now lives in the shared core, so the
bench inherits the fix at adoption time for free. Disclosed in the job's REPORT (open question 1) and left to
the manager there (CB1); the review agrees the choice "is sound and disclosed" - the item stays open until the
merge, which no commit in this worktree can complete.

## Finding 4 (NIT) - latent multi-device bug in the self-test: FIXED NOW, 25f07639cf (cheap, done ahead of "when the verdicts land")

**What changed.** `binding_selftest_map_checksum_unmap()` (binding_selftest_core.hpp) now, for `dev >= 0`,
saves the current device (`cudaGetDevice`), pins the current device to the window's (`cudaSetDevice(dev)`) for
the duration of the reserve + cycle loop, and restores the previous device on every exit path via a local
`DeviceGuard` destructor. `dev < 0` still means "the current device" and changes nothing. The review said "fix
when the verdicts land ... no action needed today"; the fix is two calls plus a guard, correct today, and the
self-test is dormant until then (all-`unmeasured` table), so landing it now changes no behaviour with the
feature OFF and removes the trap before any card ever runs `remap`. All three compat layers provide the names
(fake: src/gpu/fake/compat/cuda_runtime.h:71-72; HIP: include/maya/hip_compat/cuda_runtime.h:132/182 ->
hipGetDevice/hipSetDevice; Metal: engines/qfn/metal/include/metal_compat/cuda_runtime.h:68-69), so every build
compiles the header unchanged; `tools/check_hip_compat.py` passes.

**Test note.** `gpu_fake_binding_selftest_test` (re-run: PASS) calls `binding_selftest_run(0)`, exercising the
get-device/save path; the fake has one device, so the set/restore branch (cur != dev) is only reachable
card-side - it is exercised by the manager's on-card load-line smoke (below), and until the verdicts land the
whole self-test is dormant there too.

## Finding 5 (NIT) - mid-cycle failure leaves chunks mapped until VmmRange's destructor: NO ACTION (confirmed harmless)

Verified as the review says: the failure paths return from `binding_selftest_map_checksum_unmap()` with the
local `VmmRange r` in scope, and `~VmmRange()` calls `release()` (engines/qfn/include/strata/core/vmm.hpp:52),
which gives the mapped chunks back; on the no-VMM builds `release()` is a no-op stub. No leak, no behaviour to
change; the review marks it "no action".

## Finding 6 (NIT) - tools/check_hip_compat.py scans only src/: NO ACTION (informational; expansion is not cheap or safe here)

The tool's scans (`ptx_in_hip`, `missing_headers`, tools/check_hip_compat.py:209-235) are deliberately scoped
to the engines' tree - "the engines' sources" - with src/-specific exclusions (ik2, the fake layer) and a
gfx1201/gfx1100 `#if` evaluation; widening them to runtime/mem + engines/qfn is not a one-line change and a
widened scan would surface pre-existing engine-tree findings unrelated to this branch. The review verified the
substance itself: every CUDA name the new code uses is mapped in all three compat layers (hip_compat, fake,
metal_compat - the line numbers above), and `CUDA%d` matches the house device spelling. The tool passes
re-run here (rc 0). Recorded as a known limitation for the manager; no code changed.

## Tests run (the plan's list only, one at a time, all CPU)

- `ctest -R ^mem_binding_test$` (scratch/build): PASS (test #8, 67 checks).
- `ctest -R ^gpu_fake_binding_selftest_test$` (scratch/build): PASS (test #83; 10/10 cycles twice, probe ->
  pointer_table) - rebuilt first against the changed core header (rc 0).
- `python3 tools/check_hip_compat.py`: PASS (rc 0; the SyntaxWarning is pre-existing - same line in the
  branch's earlier scratch/hip_compat.log).
- `g++ -std=c++20 -fsyntax-only -DSAGUARO_GPU_METAL=1` over runtime/mem/src/binding_selftest.cpp with
  metal_compat first: rc 0 (scratch/metal_syntax.log) - finding 1's compile proof.

## GPU work left to the manager (not run here, per the no-GPU rule)

1. The engine's CUDA + HIP builds of `binding_selftest.cpp` + the load line (CB1) - unchanged from the job's
   REPORT.
2. The Mac/Metal build - finding 1 is fixed (efb7defe72); build and confirm the link, and that the load prints
   `binding CUDA0: copy (...)` on Metal.
3. The on-card load-line smoke - one `binding CUDA<n>: ...` line per device; today `pointer_table` on CUDA/HIP
   Linux, `copy` on Metal/Windows, every reason naming the unmeasured verdict; the self-test must NOT run while
   the table is unmeasured. With the verdicts landed, this is also where finding 4's device pin first runs on
   more than one device.
4. P2.5's remap measurement (card runs of tools/bench/vmm_remap_bench.cu -> REPORT-vmm-remap.md): fill
   `kRemapVerdictTable`'s verdict + date rows (finding 2's fix, with mem_binding_test's shipped-table checks
   updated in the same commit), have the bench adopt `binding_selftest_core.hpp` (finding 3's fix), and merge
   P2.5 with this branch.

## Commits this run

- efb7defe72 - review fix 1 (finding 1, HIGH): the Metal tree links binding_probe (engines/qfn/metal/CMakeLists.txt).
- 25f07639cf - review fix 2 (finding 4, nit): the self-test pins the current device to the window's
  (runtime/mem/include/saguaro/mem/binding_selftest_core.hpp).
- (this report) - FIX-REPORT.md, force-added past the shared info/exclude that names it (line 43), the house
  way for REPORT-*.md / FIX-REPORT.md.

Rules checked: PERF-7 (the probe + load line are unchanged in behaviour by these fixes; the <= 0.5 %
pointer-table A/B remains P2.5/p3-pointer-table's), D-025, ARCH 5.5/20, Q11/DECISIONS-ken-p3 (cited by the
changed code's contracts); no GPU, no engine, no nvidia-smi; worktree containment; relative paths only;
scratch/ for temp files; one named-path commit per fix, no `git add -A`, no stash; only the plan's test modules,
one at a time; no test weakened, no expectation changed; serve/qfn_engine.py 0-line diff; no sub-agents; no
questions asked.