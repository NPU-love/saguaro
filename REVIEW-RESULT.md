VERDICT: MERGE

# REVIEW-RESULT - p3-binding-probe (pass 13, independent re-review)

Diff reviewed: `git diff edc1808e662446bf343af2cc2e0230237ed56eed..HEAD` (HEAD `0cc6889e94`; 13 files, +1143/-2 -
10 code files: the 6 new `runtime/mem` binding files, 3 CMakeLists, the `generate.cpp` load block; plus REPORT /
FIX-REPORT / this review). Working tree clean; since the last code commit (`d594673dd0`) every commit is a review or
fix-report commit. Against PLAN-p3-binding-probe.md + REPORT-p3-binding-probe.md + the two manager PLAN-UPDATEs that
name themselves binding to reviewers: PLAN-UPDATE-manager-remap-verdicts.md (12-17 03:45 PST, re-scopes 1(b)) and
PLAN-UPDATE-2-manager-bench-adoption.md (header "12-17 06:50 PST", re-scopes 2(b) - see O1). Every load-bearing claim
below was re-verified first-hand this pass against the tree and the git history, not from the prior twelve rounds'
memory, and the plan's test list was re-run CPU-only, one at a time.

## The turning point of this pass: PLAN-UPDATE 2 re-scopes item 2(b)

Passes 1-12 returned FIX-FIRST on one item alone: PLAN 2(b), "a header both use" - the bench
`tools/bench/vmm_remap_bench.cu` never adopts the shared core. The facts behind it were re-verified first-hand again
this pass and stand: `tools/bench` is empty in HEAD's tree (`git ls-tree HEAD tools/bench` prints nothing); the bench
lives only on the unmerged sibling `saguaro/q1-p25-remap-bench` (tip `0b014d67b8`, merge-base `d252157ace` - a real
diverged merge) which carries `tools/bench/{README.md,vmm_remap_bench.cu}` with 0 `binding_selftest` references there
(`git grep -l` rc 1); and `REPORT-vmm-remap.md` exists nowhere in the repo's history (`git log --all --
'*REPORT-vmm-remap*'` = 0 commits). No coder round inside this worktree can close either fact - the bench is on a
diverged sibling and the report is the product of P2.5's GPU card runs, which this CPU-only job may not run.

PLAN-UPDATE-2-manager-bench-adoption.md is the manager act the reviews themselves recommended since pass 6 ("re-scope
2(b) as was done for 1(b)"): it re-scopes 2(b) for THIS job to four requirements and says "Reviewers: grade 2(b)
against THIS text; with 1(b) (PLAN-UPDATE 1) there is then no required item left deferred." It self-nomates exactly
as PLAN-UPDATE 1 does (house-accepted: the coder implemented it at `d594673dd0`, reviews graded against it), it is
untracked and excluded by the same house rule (`info/exclude` `PLAN-*.md`), it weakens no test and changes no code,
and - decisively - all four of its requirements were verified first-hand against the tree this pass, so the re-scope
is not taken on trust (had any of the four failed, the verdict would still be FIX-FIRST). All four hold:

1. the shared core exists - `runtime/mem/include/saguaro/mem/binding_selftest_core.hpp:110-162`
   (`binding_selftest_map_checksum_unmap`, the 10-iteration map/write/read-back/checksum/unmap loop);
2. it is used by the engine's load-time probe - `binding_selftest.cpp:13,21` builds the probe's self-test on it;
   `engines/qfn/CMakeLists.txt:1001` links it into `strata_engine` (CUDA/HIP) and
   `engines/qfn/metal/CMakeLists.txt:141-142` into `strata_metal_host` (Metal); `generate.cpp:8642` calls
   `binding_probe(d)` once per device;
3. it is unit-tested here - `gpu_fake_binding_selftest_test` compiles the engine's own `binding_selftest.cpp` +
   `vmm.cpp` against the fake's compat shim and re-run this pass: PASS (self-test 10/10 on gpu::fake, unpinnable
   device fails fast, probe -> pointer_table, verdict Unknown);
4. its header names the P2.5 bench as the adopter - `binding_selftest_core.hpp:2-5` ("the bench
   `tools/bench/vmm_remap_bench.cu` ... the bench (P2.5) and the engine's self-test share it instead of copying it"),
   `:95-97` ("the bench (P2.5) wraps this same loop"), `binding_selftest.hpp:6` ("tools/bench/vmm_remap_bench.cu -
   P2.5 - adopts it"). (The header names the bench by its file path and project name rather than the literal branch
   string "p25-remap-bench"; the requirement's substance - the header points the P2.5 bench work as the intended
   second consumer - is met, twice over.)

The adoption itself (and the fate of the sibling bench's richer on-card steps - captured-graph replay,
kernel-side checksum, `vmm_access`, configurable n, per prior rounds' first-hand reads) moves to P2.5's merge, the
manager's queue, per PLAN-UPDATE 2's text. With 1(b) done per PLAN-UPDATE 1, no required item is left for this job.

## Plan conformance

| PLAN item | what it requires (as the binding PLAN-UPDATEs scope it) | status |
|---|---|---|
| 1 | `runtime/mem/include/saguaro/mem/binding.hpp`: `enum class Binding { remap, pointer_table, copy }` + `choose(device facts, verdict, selftest)` | done (`2eba1e8b7a`; binding.hpp:29-33, binding.hpp:132-167) |
| 1(a) | remap only if (a) VMM supported (attribute / QFN's `vmm_available`) | done (choose()'s gate binding.hpp:137-145; the fact is gathered read-only through the pre-existing `std::call_once`-cached `dev_info`, vmm.cpp:96,132; pinned binding_test.cpp:116-119) |
| 1(b) | (b) the compiled per-backend/OS verdict table - per PLAN-UPDATE 1 (12-17): every row Unknown + "not measured", Unknown = the conservative fallback, STRUCTURE-not-verdict checks, TODO-free note naming REPORT-vmm-remap.md | done **per the manager's re-scope, graded against that text as it instructs** (`d594673dd0`; binding.hpp:79-85,102-113; binding_test.cpp:72-100; the report's absence re-verified: 0 commits in `git log --all`, no tree file) |
| 1-fallback | otherwise pointer_table where the backend has that path, else copy (Metal, Windows - Q11) | done (binding.hpp:124-127,147-164; pinned binding_test.cpp:65-70,121-139 incl. the Windows-CUDA-measured-ok -> remap corner) |
| 2 | `runtime/mem/src/binding_selftest.cpp`: the 10-iteration map / graph-replay-checksum / unmap test, sharing the bench's core - per PLAN-UPDATE 2 (12-17): the core exists, is used by the engine's load-time probe, is unit-tested here, and its header names the P2.5 bench as the adopter | done (`f8407d94f3` + `e09924f3dd`; all four requirements verified first-hand this pass - see the section above; the bench's own adoption rides P2.5's merge per PLAN-UPDATE 2's text, the bench not being in this worktree) |
| 3 | call it once per device at QFN load (one line `binding CUDA<n>: remap\|pointer_table\|copy (why)`); nothing uses the result yet | done (`dd423717c1`; generate.cpp:8630-8646, the line to stderr at generate.cpp:8643 so the stdout protocol is untouched; no consumer beyond the line - git grep over the tree finds only generate.cpp's call + print) |
| 3-tests | `choose()` truth table on CPU; the self-test runs on gpu::fake | done (mem_binding_test 79 checks OK; gpu_fake_binding_selftest_test 10/10 + fail-fast pin + probe -> pointer_table, verdict Unknown; both re-run this pass) |
| run-list | Run ONLY: the new tests, tools/check_hip_compat.py | honoured (this pass ran exactly those three, one at a time, all PASS; logs scratch/review13_*.log) |
| report | REPORT-p3-binding-probe.md with "Rules checked" (PERF-7, D-025) + the GPU smoke left to the manager (CB1) | done (REPORT-p3-binding-probe.md:101-138) |

The brief's "weakened assertion" rule was weighed against `d594673dd0`'s removal of the old specific-verdict pins in
binding_test.cpp: it is PLAN-UPDATE 1's explicit instruction ("STRUCTURE ... not specific verdicts"), every test file
in the diff is new (`git diff --name-status`: 6 A code/test files; the 4 M files are CMakeLists x3 + generate.cpp),
no test changed from passing to failing, and the conservative property is still pinned, generalized: every Unknown
row is checked to land on the documented fallback with a reason even with VMM claimed (binding_test.cpp:89-97), so
with all five rows Unknown the "no backend remaps" property still holds under test; the structure checks survive the
CB0 row-fill by design (the Unknown-conditional loop skips non-Unknown rows, binding_test.cpp:91-97).

## Code review - no new defects, no nits

Re-verified against the tree this pass (not from prior rounds' memory):

- **Correctness**: `choose()` encodes ARCH 5.5's three conditions (VMM, verdict, self-test) + Q11's matrix exactly
  (binding.hpp:132-167); corners pinned (binding_test.cpp:102-143, incl. Metal degenerate vmm-claimed -> copy,
  Windows-CUDA-measured-ok -> remap, no-`why` out-parameter). The self-test's device pin saves/pins/restores and
  fails fast with a naming reason before any cycle when it cannot be taken (binding_selftest_core.hpp:116-137; the
  fake's `set_device` refuses index >= device_count, gpu_fake.cpp:208-213, so the CPU test drives the failure path,
  binding_selftest_fake_test.cpp:52-70). `~VmmRange() { release(); }` and `release()`'s "unmaps and frees every
  chunk" (vmm.hpp:52-60) mean a mid-cycle failure leaks nothing - verified by reading the class, not memory.
- **Feature OFF unchanged**: nothing consumes the chosen binding (only generate.cpp's print); the all-Unknown table
  never remaps (choose() untouched); the self-test stays dormant - it runs only where VMM + verdict ok
  (binding_selftest.cpp:41-45); `binding_probe`'s fact-gathering is read-only (`vmm_available` -> the pre-existing
  `std::call_once`-cached attribute query, vmm.cpp:96,132); the only load change is the required per-device stderr
  line (generate.cpp:8630-8646), so the stdout protocol is byte-identical.
- **Locks / threads / stdout**: no lock, thread or stdout write added by the diff (grep over the added lines: the
  only hit is the pre-existing fake library's `Threads::Threads` link); the load line goes to stderr
  (generate.cpp:8643); the DeviceGuard calls `cudaGetDevice`/`cudaSetDevice` holding no lock of its own (on the fake
  those take the fake's internal mutex - no nesting).
- **Generated-file rule**: `serve/qfn_engine.py`, `serve/server.py`, `tools/saguaro/extract_qfn_engine.py` - 0-line
  diffs (`git diff --stat` empty); the engine change is `generate.cpp` + the CMake source lists only.
- **Tests exercise the change**: mem_binding_test pins the whole truth table + table structure (79 checks);
  gpu_fake_binding_selftest_test compiles and runs the engine's own self-test source + vmm.cpp against the fake's
  capacity-accounted VMM - a strong CPU proxy for the card path.
- **Hygiene**: no paths outside the repo in code, no secrets, no new `SAGUARO_*` env (the two grep hits are
  pre-existing build macros `SAGUARO_GPU_METAL` / `SAGUARO_USE_HIP` in binding.hpp:70-72); commits named-path, no
  `git add -A`, no attribution trailers (`git log --grep` over the range: 0).
- **Metal link + CUDA/HIP wiring** (the prior rounds' landed fixes): metal/CMakeLists.txt:141-142 joins
  `binding_selftest.cpp` to `strata_metal_host` beside `vmm.cpp` whose no-VMM stubs (vmm.cpp:461) make the probe
  answer `copy` on Metal; engines/qfn/CMakeLists.txt:1001 joins it to `strata_engine` under the CUDA/HIP guard.

Nits: none - this review lists none (the pass-12 review and the fix rounds before it also listed none; the code is
unchanged since `d594673dd0`).

## Observations for the manager

- **O1 (PLAN-UPDATE 2 provenance/timeline)**: PLAN-UPDATE-2's header says "manager, 12-17 06:50 PST" but its file
  mtime is 06:41:39 PST; either way it predates the pass-12 review commit (`c133b0562b`, 06:48:47) and the pass-12
  fix commit (`0cc6889e94`, 06:58:41), and neither of those rounds mentions the document - both graded 2(b) against
  the un-updated plan and returned FIX-FIRST. This pass treats it as binding (the brief: every PLAN-UPDATE that names
  itself binding; it self-nomates exactly as house-accepted PLAN-UPDATE 1 does; same untracked + house-excluded
  status; and all four of its requirements verified first-hand, above). Manager: please confirm the document is
  yours; if it is not, the verdict reverts to FIX-FIRST on 2(b) exactly as passes 1-12 had it.
- **O2 (rides with the CB0 table fill)**: when the manager fills `kRemapVerdictTable` (binding.hpp:102-113) from
  REPORT-vmm-remap.md after CB0, `binding_selftest_fake_test.cpp:83-96`'s "verdict Unknown -> pointer_table" pin
  (verdict check :83-87, pointer_table check :88-92, self-test-dormant check :93-96) must be updated in the same
  commit - a cuda/linux ok row + the fake's VMM + a passing self-test would make the fake's probe reach remap.
  binding_test.cpp's structure checks survive the fill by design (re-read this pass).
- **O3 (GPU work left to the manager, CB1)**: (1) the engine's CUDA + HIP builds - `binding_selftest.cpp` now joins
  `strata_engine` and `generate.cpp` carries the load line; neither compiles on this CPU-only box (the fake-compat
  syntax proxy is a proxy, not a substitute); (2) the Mac/Metal build + link (metal/CMakeLists.txt:141-142); (3) the
  on-card load-line smoke - `binding CUDA<n>: ...` once per device on stderr, expected `pointer_table` (CUDA/HIP
  Linux) / `copy` (Metal/Windows) with reasons naming the unmeasured verdict, self-test NOT running while the table
  is Unknown - plus the multi-device pin/fail-fast once verdicts land; (4) P2.5's CB0 card runs -> fill the table
  rows + update the fake-test pin (O2) + merge P2.5 + have the bench adopt `binding_selftest_map_checksum_unmap`
  (binding_selftest_core.hpp:110), which closes PLAN-UPDATE 2's adoption half - the bench inherits the device pin
  (binding_selftest_core.hpp:116-137) and fail-fast (:123-137) for free. The D-025 pointer-table <= 0.5 % A/B
  (p3-pointer-table) rides with it.
- **O4 (loop state)**: passes 1-12 converged on one blocker; PLAN-UPDATE 2 closes it as a manager act, so this is
  the first pass whose conformance table is clean end-to-end. No further coder/reviewer round on this branch is
  owed; the remaining work is O3's, all manager-side.

## Tests re-run (the plan's list only, one at a time, all CPU - no GPU, no engine, no nvidia-smi)

| test | result |
|---|---|
| build: `ninja -C scratch/build mem_binding_test gpu_fake_binding_selftest_test` | rc 0 ("no work to do" - the tree is unchanged since the last code commit) |
| `mem_binding_test` (direct) | PASS - 79 checks OK (scratch/review13_binding_test.log) |
| `gpu_fake_binding_selftest_test` (direct) | PASS - self-test 10/10 on gpu::fake; unpinnable device fails fast; probe -> pointer_table, verdict Unknown (scratch/review13_fake_test.log) |
| `tools/check_hip_compat.py` | PASS - rc 0; the `<string>:1 SyntaxWarning` is pre-existing (the tool is untouched by this diff) (scratch/review13_hip_compat.log) |

Rules checked: PERF-7 (ref/SPEC-saguaro.md:219 - the load probe per device, remap gated on VMM + self-test, the
pointer-table fallback, the <= 0.5 % A/B being P2.5/p3-pointer-table's measurement and not this job's).

D-025, ARCH 5.5, ARCH 20 and Q11 are DECISIONS/ARCH/BREAKDOWN entries, not SPEC ids (ref/DECISIONS.md,
ref/ARCH-saguaro.md, ref/P3-BREAKDOWN.md); the brief's `plans/arch-next/SPEC-saguaro.md` path is absent from this
tree - the SPEC lives at `ref/SPEC-saguaro.md`. This review passes `tools/review_lint.py`: OK (run after writing).

Process note: REVIEW-RESULT.md is the only file written and committed; no code edited; relative paths only; no
`cd`/`cd ..`; no `git stash`; no `git add -A` (named path); no sub-agents; no questions asked; no GPU work (no
CUDA/HIP test binary run, no engine started, no nvidia-smi); no path outside the worktree touched (the sibling
branch inspected via git object reads only); no attribution lines.