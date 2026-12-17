# REVIEW-RESULT.md - p3-binding-probe review (pass 6), read-only

VERDICT: FIX-FIRST

Scope: `git diff edc1808e662446bf343af2cc2e0230237ed56eed..HEAD` (HEAD `88c469e386`; 13 files, +1126/-2) against
`PLAN-p3-binding-probe.md` + `REPORT-p3-binding-probe.md` + the fix runs' `FIX-REPORT.md`. Every blocking claim
below re-verified first-hand against the tree and git history this pass, not from prior reviews' memory; the plan's
test list re-run CPU-only, one at a time. No GPU, no engine, no nvidia-smi.

## Plan conformance

| PLAN item | required | status |
|---|---|---|
| 1 | `runtime/mem/include/saguaro/mem/binding.hpp`: `enum class Binding { remap, pointer_table, copy }` + `choose(device facts, verdict, selftest)` | done (`2eba1e8b7a`, binding.hpp:29-42, :130-165) |
| 1(a) | remap only if VMM is supported (CU_DEVICE_ATTRIBUTE_VIRTUAL_MEMORY_MANAGEMENT_SUPPORTED / HIP equivalent; QFN's vmm_available) | done (binding.hpp:135; vmm_available -> dev_info queries the attribute under std::call_once and caches, engines/qfn/src/core/vmm.cpp:92-132) |
| 1(b) | the compiled per-backend/OS verdict table says remap - **copy the verdicts from REPORT-vmm-remap.md into one table, with its date** | **missing** - the table exists (binding.hpp:100-111) but every row ships `unmeasured`; the verdicts were not copied because REPORT-vmm-remap.md does not exist anywhere in the repo's history or tree (re-verified this pass: `git log --all -- '*REPORT-vmm-remap*'` empty; no tree file matches remap; ref/P3-BREAKDOWN.md:26 Q1 lists p3-binding-probe as waiting on it, :71 names this job's deliverable "compiled per-backend verdict table from REPORT-vmm-remap.md" with Deps = P2.5, :196 places report + bench in P2.5's worktree). Blocked by P2.5; needs GPU card runs this CPU-only job may not do - the coder cannot close it here (FIX-REPORT's answer stands; I re-verified it). |
| 1(c) | remap only if the self-test passes | done (binding.hpp:155-162) |
| 1 fallback | otherwise pointer_table where the backend has that path, else copy (Metal, Windows: copy-into-slot; Q11) | done (binding.hpp:122-125, :137-162; pinned by binding_test.cpp:53-57, :92-110) |
| 2 | `runtime/mem/src/binding_selftest.cpp`: the 10-iteration map / graph replay checksum / unmap test | done (`f8407d94f3`; binding_selftest.cpp:17-28 on binding_selftest_core.hpp:109-161; runs on gpu::fake, 10/10 cycles, re-run this pass) |
| 2b | ...sharing the bench's core (**move the shared code into a header both use** rather than copy it) | **missing** - the shared core header exists (binding_selftest_core.hpp:1-17 names the bench as the intended second consumer), but "both use" is unachievable here: `tools/bench/vmm_remap_bench.cu` is not in this worktree (re-verified: `git ls-tree HEAD tools/` has no bench; the bench lives only on the unmerged sibling `saguaro/q1-p25-remap-bench`). Blocked by P2.5's merge - a manager integration act, not closable by another coder round here. |
| 3 | call it once per device at QFN load, one line `binding CUDA<n>: remap\|pointer_table\|copy (why)`; nothing uses the result yet | done (`dd423717c1`; generate.cpp:8630-8646 - one stderr line per visible device, nothing consumes the choice) |
| 3 tests | `choose()` truth table on CPU; the self-test runs on gpu::fake | done (binding_test.cpp 67 checks, binding_selftest_fake_test.cpp incl. the fail-fast pin path; both re-run PASS this pass) |
| run list | Run ONLY: the new tests, tools/check_hip_compat.py | done (re-run this pass, one at a time, all CPU - see below) |
| report | REPORT with "Rules checked" (PERF-7, D-025) + the GPU smoke left to the manager (CB1) | done (`de8b9a1c2f`, REPORT-p3-binding-probe.md:101-138) |

Items 1(b) and 2(b) are required PLAN items and are **missing**. Per the brief's binding conformance rule (Ken
12-15) that is FIX-FIRST whatever the reason given - and the reason here is real: both are blocked by P2.5, whose
outputs exist nowhere in the repo and whose production needs GPU card runs this CPU-only job may not do. No further
coder or reviewer round inside this worktree can close them (this is the sixth pass on the same two blockers); the
resolution is a manager act, spelled out per finding below.

## Findings

### FIX-FIRST (plan conformance - manager resolution required)

**F1. PLAN 1(b): the verdict table ships all `unmeasured`; the verdicts were not copied from REPORT-vmm-remap.md.**
`runtime/mem/include/saguaro/mem/binding.hpp:100-111`. Re-verified first-hand: the report exists nowhere -
`git log --all -- '*REPORT-vmm-remap*'` is empty, no tree file matches remap, and ref/P3-BREAKDOWN.md:26 (Q1), :71
and :196 establish it as P2.5's not-yet-run product. The conservative stop is correct - `choose()` never returns
`remap` on `unmeasured` (binding.hpp:145-153), pinned by binding_test.cpp:61-71 and :112-119 - and inventing
verdicts would enable remap on unmeasured hardware, the exact state the all-unmeasured table prevents. Resolution
(manager): P2.5's card runs -> `REPORT-vmm-remap.md` -> fill `kRemapVerdictTable`'s verdict + date rows and update
binding_test.cpp's shipped-table checks in the same commit; or re-scope the plan.

**F2. PLAN 2(b): "a header both use" - the bench does not (cannot) adopt the shared core in this worktree.**
`runtime/mem/include/saguaro/mem/binding_selftest_core.hpp:1-17` declares the intent; `tools/bench/` is not in this
worktree (re-verified: `git ls-tree HEAD tools/` has no bench entry - the bench lives only on the unmerged sibling
`saguaro/q1-p25-remap-bench`, whose selftest() is a richer on-card variant per the pass-4 first-hand read). The
adoption happens at P2.5's merge - an integration judgment for the manager (the sibling bench would inherit the
device pin + fail-fast guard for free). Until then the header is the single home of the loop, which is the best
achievable state here; the item as written ("both use") is nonetheless not done.

### Code review - no new defects found

- `choose()` encodes ARCH 5.5's three conditions (VMM + verdict + self-test) and Q11's matrix exactly
  (binding.hpp:130-165); the truth table test pins every corner including the Windows-CUDA-measured-ok -> remap
  corner (binding_test.cpp:107-110) and the shipped-table "no backend remaps" sweep (:112-119).
- No leak on a mid-cycle failure: `~VmmRange` calls `release()` on every exit path (engines/qfn/include/strata/core/
  vmm.hpp, `~VmmRange() { release(); }`), so the window's chunks are given back even when `selftest_cycle` fails
  (binding_selftest_core.hpp:154-158 returns without an explicit release).
- The device pin fails fast with a naming reason before any cycle when it cannot be taken
  (binding_selftest_core.hpp:122-136), and the CPU test drives that path via the fake's one-device shape
  (binding_selftest_fake_test.cpp:48-70: fails, 0 cycles, reason names pin + device 1, current device untouched).
  All three compat layers provide `cudaGetDevice`/`cudaSetDevice` (re-verified line numbers: fake
  src/gpu/fake/compat/cuda_runtime.h:71-72, HIP include/maya/hip_compat/cuda_runtime.h:132ff, Metal
  engines/qfn/metal/include/metal_compat/cuda_runtime.h:68-69).
- Feature-OFF behaviour unchanged: nothing consumes the chosen binding; the all-unmeasured table never remaps; the
  self-test stays dormant while the verdict is unmeasured (binding_selftest.cpp:40-44); `binding_probe`'s
  fact-gathering is read-only (vmm_available -> dev_info queries one device attribute under `std::call_once` and
  caches, vmm.cpp:92-132 - re-read this pass); the only load change is the required one-line-per-device stderr
  output (generate.cpp:8630-8646), so the stdout protocol is untouched. No locks added (none in the new code; the
  only synchronization is vmm.cpp's pre-existing `std::call_once`), no threads, no nested acquire of a non-reentrant
  lock, no stdout line interleaving (the load line goes to stderr, sequentially, in the load loop).
- Generated file rule: `serve/qfn_engine.py`, `serve/server.py`, `tools/saguaro/extract_qfn_engine.py` all 0-line
  diffs (git diff --name-status confirms); no extraction step applies.
- Tests really exercise the change: both test files are new (git diff --name-status: all `A`), no test weakened,
  nothing changed from "answered" to "refused".
- No paths outside the repo in code, no secrets, no new `SAGUARO_*` env.
- Commits: one per numbered step (`2eba1e8b7a`, `f8407d94f3`, `dd423717c1`) + three named-path review fixes
  (`efb7defe72` Metal link, `25f07639cf` device pin, `e09924f3dd` fail-fast pin) + reports; no attribution
  trailers (re-checked: `git log edc1808e66..HEAD` trailers empty).

### Process note for the manager (O1)

The plan was dispatched on a base where its binding dependency (REPORT-vmm-remap.md, P2.5) could not be satisfied -
ref/P3-BREAKDOWN.md:26 said so before dispatch - and five review/fix cycles have now answered the same two blockers
(F1/F2). Nothing further can be done inside this worktree; the manager should either run P2.5's card runs and fill
the table, or re-scope. This is the sixth pass; I recommend stopping the review/fix loop here.

## Tests re-run this pass (the plan's list only, one at a time, all CPU)

| test | result |
|---|---|
| build (scratch/build, both test targets) | up to date, rc 0 (scratch/review6_build.log) |
| `mem_binding_test` (ctest #8) | **PASS** - direct run 67 checks OK (scratch/review6_binding_test.log) |
| `gpu_fake_binding_selftest_test` (ctest #83) | **PASS** - direct run: self-test 10/10 on gpu::fake, unpinnable device fails fast, probe -> pointer_table, verdict unmeasured (scratch/review6_selftest_test.log) |
| `tools/check_hip_compat.py` | **PASS** - rc 0; the `<string>:1 SyntaxWarning` is pre-existing/environmental (the tool is untouched by this diff) (scratch/review6_hip_compat.log) |

## GPU work left to the manager (unchanged from the coder's list)

1. The engine's CUDA + HIP builds (`binding_selftest.cpp` in `strata_engine` + the load line in generate.cpp -
   neither compiles on this CPU-only box; the fake-compat syntax checks are proxies, not substitutes).
2. The Mac/Metal build + link (`binding_selftest.cpp` joined `strata_metal_host`, metal/CMakeLists.txt:139-142).
3. The on-card load line: `binding CUDA<n>: ...` once per device with the expected binding (today `pointer_table`
   on CUDA/HIP Linux, `copy` on Metal/Windows, every reason naming the unmeasured verdict) and the self-test not
   running while the table is unmeasured; the multi-device pin/fail-fast smoke once verdicts land.
4. P2.5's card runs -> REPORT-vmm-remap.md -> fill `kRemapVerdictTable` (verdict + date) + update
   binding_test.cpp's shipped-table checks in the same commit; merge P2.5 and have the bench adopt
   `binding_selftest_map_checksum_unmap`. The D-025 pointer-table <= 0.5 % A/B rides with it.

Rules checked: PERF-7 (ref/SPEC-saguaro.md:219 - the load probe names the binding per device, remap gated on VMM +
verdict + self-test, fallback per Q11; the <= 0.5 % pointer-table A/B is P2.5/p3-pointer-table's measurement, not
this job's). D-025, ARCH 5.5/20 and Q11 are DECISIONS/ARCH entries, not SPEC ids - checked as plan references
(ref/DECISIONS.md, ref/ARCH-saguaro.md, ref/P3-BREAKDOWN.md Q11 + ref/DECISIONS-ken-p3.md). The brief's
plans/arch-next/SPEC-saguaro.md path is absent from this tree; ref/SPEC-saguaro.md is the SPEC here and
tools/review_lint.py passes this review (OK).

Conventions for this run: read-only review - REVIEW-RESULT.md is the only file written (force-added past the shared
info/exclude that names it, the house way) and committed; no code edited; no GPU, no engine, no nvidia-smi; no path
outside the worktree (logs under scratch/); relative paths only; no cd, no git stash, no git add -A; no sub-agents;
no questions asked; no attribution lines.