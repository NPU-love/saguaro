# REVIEW-RESULT.md - p3-binding-probe, review pass 5 (diff edc1808e66..HEAD, HEAD b1d89fb71c)

VERDICT: FIX-FIRST

Reviewer: local agent, unattended, read-only (REVIEW-RESULT.md the only file written). Reviewed
`git diff edc1808e662446bf343af2cc2e0230237ed56eed..HEAD` (13 files, +1215/-2) against
PLAN-p3-binding-probe.md + REPORT-p3-binding-probe.md + the fix runs' FIX-REPORT.md. Every blocking claim
re-verified first-hand against the tree and the git history (not from the prior reviews' memory), and the
plan's test list re-run CPU-only, one at a time. This is the fifth review pass on this diff; the two FIX-FIRST
items below are the same two the passes 1-4 raised, and they cannot be closed by any further coder or reviewer
round inside this worktree - the resolution is a manager act (spelled out per finding).

## Why FIX-FIRST (the brief's binding conformance rule)

The brief: "Any required item missing or 'deferred' by the coder is FIX-FIRST, never MERGE / MERGE-WITH-NITS,
whatever the reason given." Two required PLAN items are missing - PLAN 1(b) (the verdicts copied from
REPORT-vmm-remap.md into the table) and PLAN 2(b) (the shared core being "a header both use", i.e. the bench
adopting it). Both are blocked by the same upstream dependency, P2.5, whose outputs exist nowhere in this repo
and which require GPU card runs this CPU-only job may not perform. The code that landed is correct and the
all-`unmeasured` table is the right conservative stop (inventing verdicts would enable remap on unmeasured
hardware - the exact state the empty table prevents), but the brief's rule admits no merge verdict while a
required item is missing.

## Plan conformance

Every numbered item the PLAN (and the binding refs it names: ref/P3-BREAKDOWN.md Q1/Q11, ref/DECISIONS.md
D-025, ref/ARCH-saguaro.md 5.5/20) requires, each marked done (commit) or missing:

| # | PLAN item (requirement) | status | evidence |
|---|---|---|---|
| 1 | `runtime/mem/include/saguaro/mem/binding.hpp`: `enum class Binding { remap, pointer_table, copy }` + `choose(device facts, verdict, selftest)` | done | `2eba1e8b7a`; binding.hpp:29-33 (enum), binding.hpp:130-165 (choose) |
| 1(a) | remap only if VMM supported (CU_DEVICE_ATTRIBUTE_VIRTUAL_MEMORY_MANAGEMENT_SUPPORTED / HIP equivalent; QFN's `vmm_available`, include/strata/core/vmm.hpp) | done | binding.hpp:135-143; binding_selftest.cpp:34 (`vmm_available(dev)`); engines/qfn/src/core/vmm.cpp:96-132 (the attribute query, cached under `std::call_once`) |
| 1(b) | the compiled per-backend/OS verdict table says remap - **copy the verdicts from REPORT-vmm-remap.md into one table, with its date** | **missing** | the table exists (binding.hpp:100-111) but every row is `RemapVerdict::unmeasured`; the source report does not exist to copy from - re-verified first-hand this pass: `git log --all -- '*REPORT-vmm-remap*'` empty, `git ls-tree -r HEAD` has no file matching "remap", `tools/bench/` absent from this worktree, ref/P3-BREAKDOWN.md:26 (Q1: "p3-binding-probe ... wait for REPORT-vmm-remap.md", "P2.5 must finish before P3 item 6"), :71 (this job's deliverable = "compiled per-backend verdict table from REPORT-vmm-remap.md", Deps = **P2.5**), :196 (report + bench live in P2.5's worktree). Blocked by P2.5's GPU card runs; not closable in this worktree |
| 1(c) | remap only if the self-test passes | done | binding_selftest.cpp:40-44 (self-test run only where VMM + verdict `ok`); binding.hpp:155-162 |
| 1(d) | otherwise `pointer_table` where that path exists for the backend, else `copy` (Metal, Windows: today's copy-into-slot; Q11) | done | binding.hpp:122-125 (`has_pointer_table_path`), binding.hpp:130-165; pinned by binding_test.cpp:52-57, :92-110 |
| 2 | `runtime/mem/src/binding_selftest.cpp`: the 10-iteration map / graph-replay checksum / unmap test | done | `f8407d94f3`; binding_selftest.cpp:17-28; binding_selftest_core.hpp:109-161 (10 cycles, checksum per cycle, fail on first mismatch); graph replay off-card degrades to read-back (documented, binding_selftest_core.hpp:13-17) |
| 2(b) | **sharing the bench's core - "move the shared code into a header both use rather than copy it"** | **missing** | the shared header exists (binding_selftest_core.hpp:1-5 names the bench as the intended second consumer) but `tools/bench/vmm_remap_bench.cu` is not in this worktree (P2.5's; `git ls-tree HEAD tools/` has no bench), so "a header both use" is unachievable here - the coder created the header for the bench to adopt at P2.5's merge. Blocked by the same dependency; not closable in this worktree |
| 3 | call the probe once per device at QFN load; one line `binding CUDA<n>: remap\|pointer_table\|copy (why)`; nothing uses the result yet | done | `dd423717c1`; generate.cpp:8630-8646 (one `binding_probe(d)` + one stderr line per device; `cudaGetDeviceCount` failure degrades to one device, `cudaGetLastError` cleared); nothing consumes the choice (grep: no other caller) |
| 3 (tests) | `choose()` truth table on CPU; the self-test runs on gpu::fake | done | `2eba1e8b7a` (binding_test.cpp, 67 checks), `f8407d94f3` (binding_selftest_fake_test.cpp on gpu::fake); both re-run green this pass (below) |
| 3 (run list) | Run ONLY: the new tests, tools/check_hip_compat.py | done | the coder ran exactly those; this review re-ran exactly those, one at a time (below) |
| 4 | REPORT-p3-binding-probe.md with "Rules checked" (PERF-7, D-025) + the GPU smoke left to the manager (CB1) | done | `de8b9a1c2f`; REPORT-p3-binding-probe.md:101-123 (Rules checked), :125-138 (the manager's GPU list) |

Fix commits landed during the review cycles, all re-verified against the tree this pass: `efb7defe72`
(binding_selftest.cpp joins `strata_metal_host` beside vmm.cpp, engines/qfn/metal/CMakeLists.txt:139-142, so the
Metal tree links `binding_probe` and answers `copy` via vmm.cpp's no-VMM stubs, vmm.cpp:461-463), `25f07639cf`
(the self-test's DeviceGuard saves/pins/restores the current device, binding_selftest_core.hpp:115-136),
`e09924f3dd` (a pin that cannot be taken fails fast with a naming reason before any cycle runs,
binding_selftest_core.hpp:122-136).

## Findings by severity

### HIGH - FIX-FIRST (manager action required; no coder round inside this worktree can close them)

1. **PLAN 1(b) missing: the verdict table ships all `unmeasured`.** binding.hpp:100-111. The plan requires
   copying REPORT-vmm-remap.md's verdicts + dates into `kRemapVerdictTable`; that report exists nowhere in the
   repo or its history (re-verified: `git log --all -- '*REPORT-vmm-remap*'` empty; no tree file matches
   "remap"; ref/P3-BREAKDOWN.md:26 Q1 lists this job as waiting on it; :71 names it this job's deliverable with
   Deps = P2.5; :196 places it in P2.5's worktree). Filling the table with anything today would invent
   measurements - an `ok` row would enable remap on unmeasured hardware, the exact state the all-`unmeasured`
   table prevents (`choose()` never remaps unmeasured, binding.hpp:145-153, pinned by binding_test.cpp:61-71,
   :112-119). **Resolution (manager):** run P2.5's card measurements -> produce REPORT-vmm-remap.md -> fill the
   `verdict` + `date` rows and update binding_test.cpp's shipped-table expectations (binding_test.cpp:61-71,
   :112-119) in the same commit; or re-scope the plan. Until then no device can remap, by design.
2. **PLAN 2(b) missing: "a header both use" - the bench does not exist in this worktree.**
   binding_selftest_core.hpp:1-5. The shared core was created for `tools/bench/vmm_remap_bench.cu` (P2.5's) to
   adopt, but that bench is not in this worktree (`git ls-tree HEAD tools/` has no bench; it lives only on the
   unmerged sibling), so the "both use" half of the requirement is unachievable here. The FIX-REPORTs' claim
   that the sibling's `selftest()` is a richer on-card variant (captured-graph replay, stall check) making the
   adoption an integration judgment was checked against the pass-4 excerpt and is plausible; either way the
   adoption happens at P2.5's merge, not here. **Resolution (manager):** merge P2.5 and have the bench adopt
   `binding_selftest_map_checksum_unmap()` (it inherits the device pin + fail-fast for free), or re-scope.

### No new code defects this pass (re-verified first-hand)

- `choose()` encodes ARCH 5.5's three conditions and Q11's matrix exactly (binding.hpp:130-165); the truth
  table test pins every branch including the degenerate Metal-claims-VMM case and the measured-Windows-CUDA
  remap corner (binding_test.cpp:73-110).
- No leak on a mid-cycle self-test failure: `~VmmRange()` releases (vmm.hpp:51-52), and the early returns in
  `selftest_cycle` / `binding_selftest_map_checksum_unmap` destroy the local range (binding_selftest_core.hpp:60-90,
  :147-158).
- Device pin: fail-fast before any cycle when `cudaGetDevice`/`cudaSetDevice` fails (binding_selftest_core.hpp:122-136);
  the CPU test drives the failure path through the fake's one-device shape (gpu_fake.cpp:208-215 refuses
  device >= device_count; binding_selftest_fake_test.cpp:48-70 - fails, 0 cycles, reason names pin + device 1,
  current device untouched).
- Feature OFF unchanged: nothing consumes the chosen binding; the all-`unmeasured` table never returns remap;
  the self-test stays dormant (binding_selftest.cpp:40-44); `binding_probe`'s fact-gathering is read-only
  (`vmm_available` -> `dev_info` queries one device attribute under `std::call_once` and caches, vmm.cpp:96-132);
  the only load change is the required stderr line (generate.cpp:8643). No locks added; no nested acquire of a
  non-reentrant lock (the fake's mutexes are taken one at a time, gpu_fake.cpp:201-216); the load line goes to
  stderr, so the stdout line protocol is untouched; no threads introduced.
- Generated files: `serve/qfn_engine.py`, `serve/server.py`, `tools/saguaro/extract_qfn_engine.py` all 0-line
  diffs (`git diff --stat edc1808e66..HEAD -- serve/ tools/saguaro/extract_qfn_engine.py` empty) - the engine's
  C++ source was changed directly, no extraction step applies.
- Tests: every test file is new (`git diff --name-status`: all `A`); nothing weakened, nothing changed from
  "answered" to "refused/fails". The tests exercise the change: `mem_binding_test` pins `choose()`'s whole truth
  table; `gpu_fake_binding_selftest_test` compiles the real `binding_selftest.cpp` + `vmm.cpp` against the fake
  and runs the 10-iteration loop + the pin failure path + the probe. The load line in generate.cpp is not
  compiled on this CPU-only box (no CUDA/HIP toolkit); the coder's syntax-only proxy + the manager's engine
  builds (below) are the coverage for it.
- No paths outside the repo in code, no secrets, no new `SAGUARO_*` env (the settings come from the compiled
  table). Commits: one per plan step + one per fix, named paths only, no attribution trailers
  (`git log edc1808e66..HEAD --grep='Co-Authored\|Claude-Session\|Assisted-by'` empty).

### Process note (for the manager; nothing in the tree)

The plan was dispatched on a base where its binding dependency (P2.5's REPORT-vmm-remap.md + bench) could not
be satisfied - ref/P3-BREAKDOWN.md:26 Q1 said so before dispatch ("PLAN P2.5 must finish before P3 item 6").
Four review/fix cycles have now answered the same two blockers; further rounds inside this worktree cannot
change the verdict. The manager should either run P2.5 (card time: ~40 min per host per the breakdown) and
then do the two fills above, or re-scope the plan item.

## Tests re-run (the plan's list only, one at a time, all CPU; no GPU, no engine, no nvidia-smi)

Build: `scratch/build` up to date at HEAD (`ninja: no work to do`, rc 0).

| test | result |
|---|---|
| `mem_binding_test` (ctest #8) | **Passed** (0.00 s; direct run: 67 checks OK) |
| `gpu_fake_binding_selftest_test` (ctest #83) | **Passed** (0.98 s; direct run: self-test 10/10 on gpu::fake, unpinnable device fails fast, probe -> pointer_table, verdict unmeasured) |
| `tools/check_hip_compat.py` | **Passed** (rc 0; "every CUDA name and header the HIP build compiles has a mapping..."; the `<string>:1 SyntaxWarning` is pre-existing/environmental - the tool is untouched by this diff and its scan does not cover the new files, whose CUDA names were hand-verified mapped in include/maya/hip_compat by the coder and re-checked here) |

## GPU work left to the manager (not run here; listed per the brief)

1. The engine's CUDA + HIP builds: `binding_selftest.cpp` now compiles into `strata_engine`
   (engines/qfn/CMakeLists.txt:1000-1001) and `generate.cpp` carries the load line; neither is compiled on this
   CPU-only box. Build and confirm the new TU + the load line compile and link.
2. The Mac/Metal build + link: `binding_selftest.cpp` joins `strata_metal_host`
   (engines/qfn/metal/CMakeLists.txt:139-142); the syntax-only proxy passed, the real build is the manager's.
3. The on-card load-line smoke: start the engine on a card, confirm `saguaro generate: binding CUDA<n>: ...`
   prints once per device (today: `pointer_table` on CUDA/HIP Linux, `copy` on Metal/Windows, every reason
   naming the unmeasured verdict) and that the self-test does not run while the table is unmeasured; once
   verdicts land, the multi-device pin/fail-fast path.
4. P2.5's card runs (REPORT-vmm-remap.md + tools/bench/vmm_remap_bench.cu): measure the remap verdict per
   backend/OS, fill `kRemapVerdictTable`'s verdict + date rows (+ binding_test.cpp's shipped-table checks in
   the same commit), and have the bench adopt `binding_selftest_core.hpp` - this closes FIX-FIRST findings 1/2.

Rules checked: PERF-7 (ref/SPEC-saguaro.md:219; D-025 / ARCH 5.5 / ARCH 20 / Q11 are DECISIONS/ARCH entries,
not SPEC ids - the brief's plans/arch-next path is absent from this tree, ref/SPEC-saguaro.md +
tools/review_lint.py present). This review passes tools/review_lint.py.