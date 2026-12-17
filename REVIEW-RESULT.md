# REVIEW-RESULT - p3-binding-probe (pass 12)

VERDICT: FIX-FIRST

Independent re-review of `git diff edc1808e66..HEAD` (HEAD `db36978821`; 13 files, +1165/-2) against
PLAN-p3-binding-probe.md, REPORT-p3-binding-probe.md, the fix rounds' FIX-REPORT.md and the manager's
PLAN-UPDATE-manager-remap-verdicts.md (in the worktree; its instruction "Reviewers: grade 1(b) against THIS text"
is followed). Since the pass-11 review the only commit is that review's own REVIEW-RESULT.md - no code changed -
so every load-bearing claim below was re-verified first-hand against the tree and the git history, not from prior
rounds' memory, and the plan's test list was re-run CPU-only one at a time.

## Plan conformance

| PLAN item | what it requires | status |
|---|---|---|
| 1 | `runtime/mem/include/saguaro/mem/binding.hpp`: `enum class Binding { remap, pointer_table, copy }` + `choose(device facts, verdict, selftest)` | done (`2eba1e8b7a` + fixes; binding.hpp:29-33, binding.hpp:132-167) |
| 1(a) | remap only if (a) VMM supported | done (binding.hpp:137-145; pinned binding_test.cpp:116-119) |
| 1(b) | (b) the compiled per-backend/OS verdict table, verdicts copied from REPORT-vmm-remap.md with its date | done **per the manager's PLAN-UPDATE re-scope** (graded against that text as it instructs): REPORT-vmm-remap.md exists nowhere in the repo's history (git log --all -- '*REPORT-vmm-remap*' = 0 commits), so the table ships all five rows `unknown` + "not measured" (binding.hpp:102-113), Unknown never remaps (binding.hpp:147-155), the structure-not-verdict checks (binding_test.cpp:72-100) survive the CB0 row-fill by design, and the TODO-free note names REPORT-vmm-remap.md as the fill source (binding.hpp:79-85). Commit `d594673dd0`. |
| 1-fallback | else pointer_table where the backend has that path, else copy (Metal, Windows; Q11) | done (binding.hpp:121-127; pinned binding_test.cpp:65-70, :121-139) |
| 2 | `runtime/mem/src/binding_selftest.cpp`: the 10-iteration map / graph-replay-checksum / unmap test, "sharing the bench's core (move the shared code into a header both use rather than copy it)" | half done - see 2(b) |
| 2(a) | the self-test + a shared core header (not a copy) | done (`f8407d94f3` + fixes; binding_selftest_core.hpp:110-162, binding_selftest.cpp:17-28, fake test binding_selftest_fake_test.cpp:26-46 - 10/10 on gpu::fake) |
| 2(b) | the shared core is the one **both** the bench and the engine's self-test use | **missing (deferred by the coder - FIX-FIRST per the brief; finding F1)** |
| 3 | one `binding_probe(d)` call per device at QFN load, printing `binding CUDA<n>: ... (why)`; nothing consumes the result yet | done (`dd423717c1`; generate.cpp:8630-8646, the line goes to stderr at generate.cpp:8643; nothing consumes the binding) |
| 3-tests | `choose()` truth table on CPU; the self-test runs on gpu::fake | done (mem_binding_test 79 checks OK; gpu_fake_binding_selftest_test 10/10 + fail-fast pin + probe -> pointer_table, verdict Unknown; both re-run this pass) |
| run-list | run ONLY the new tests + tools/check_hip_compat.py | honoured (this pass: the two tests one at a time + the tool; all PASS) |

Required item 2(b) is missing/deferred, so the brief's binding conformance rule makes this FIX-FIRST whatever the
reason - see F1 for the resolution, which is a manager act.

## Findings

### F1 (FIX-FIRST, plan conformance): PLAN 2(b) - the bench never adopts the shared core

PLAN 2 says the shared core is one "a header **both** use" - the engine's self-test and P2.5's bench
`tools/bench/vmm_remap_bench.cu`. The first half is done and is the best achievable state in this worktree:
`binding_selftest_core.hpp` exists, names the bench as the intended second consumer (binding_selftest_core.hpp:2-5),
is used by `binding_selftest.cpp` + its CPU test, and carries the device pin (binding_selftest_core.hpp:116-137)
and the pin fail-fast (binding_selftest_core.hpp:123-137) the bench inherits for free at adoption. The second half
is missing, re-verified first-hand this pass:

- `tools/bench/` is not in HEAD (`git ls-tree HEAD tools/bench` empty; the tools/ entries matching "bench" are
  unrelated python files - maya_bench.py, needle_bench.py, test_bench.py, test_maya_bench_compare.py).
- The bench lives only on the unmerged sibling `saguaro/q1-p25-remap-bench` (merge-base `d252157ace` - a real
  diverged merge) with 0 `binding_selftest` references (`git grep binding_selftest saguaro/q1-p25-remap-bench --
  tools/` rc 1 - the adoption has not happened there either).
- `REPORT-vmm-remap.md` - the verdicts' source - exists nowhere in the repo's history (0 commits; no tree file),
  and ref/P3-BREAKDOWN.md Q1 lists this job as waiting on it with Deps = P2.5.

No coder round inside this worktree can close it: pulling the bench in would create a diverged add/add conflicting
at precisely the merge the resolution depends on and ship a GPU-only adaptation unverifiable on this CPU-only box
(cards off-limits); the sibling's `selftest()` is a richer on-card variant (captured-graph replay, kernel-side
checksum, configurable n, its own driver-API wrappers - per the pass-4/7/9 first-hand reads), so "both use" is an
integration judgment; and re-scoping 2(b) via a PLAN-UPDATE (as the manager did for 1(b)) is likewise a manager act.
**Resolution for the manager:** (a) merge P2.5 and have the bench adopt
`binding_selftest_map_checksum_unmap()` (binding_selftest_core.hpp:110), deciding the richer on-card steps' fate; or
(b) re-scope 2(b) with a PLAN-UPDATE as was done for 1(b).

### Code review: no new defects

Re-verified against the tree this pass, nothing to fix:

- `choose()` encodes ARCH 5.5's three conditions + Q11's matrix exactly (binding.hpp:132-167); corners pinned by
  binding_test.cpp:102-143, including Windows-CUDA-measured-ok -> remap (:138-139) and Metal-degenerate-claims-VMM
  -> copy (:129-130). The all-Unknown table never remaps (binding.hpp:147-155).
- The self-test fails fast with a naming reason before any cycle when the pin cannot be taken
  (binding_selftest_core.hpp:123-137; the fake drives that path, binding_selftest_fake_test.cpp:48-70);
  `~VmmRange` releases on every exit so a mid-cycle failure leaks nothing.
- The Metal link fix stands (engines/qfn/metal/CMakeLists.txt:139-142 - binding_selftest.cpp joins
  strata_metal_host beside vmm.cpp); the CUDA/HIP wiring stands (engines/qfn/CMakeLists.txt:1000-1001).
- Feature-OFF behaviour unchanged: nothing consumes the chosen binding, the all-Unknown table never remaps, the
  self-test stays dormant while the verdict is Unknown (binding_selftest.cpp:41-45), `binding_probe`'s
  fact-gathering is read-only (pre-existing std::call_once-cached attribute query in vmm.cpp), and the only load
  change is the required per-device line - to **stderr** (generate.cpp:8643) - so the stdout protocol is untouched.
- No locks added, no nested acquire of a non-reentrant lock, no threads, no stdout line interleaving (grep over the
  diff's added code lines: 0 hits).
- Generated-file rule: `serve/qfn_engine.py`, `serve/server.py`, `tools/saguaro/extract_qfn_engine.py` 0-line diffs
  (`git diff --stat` empty); the engine source touched is `engines/qfn/src/program/generate.cpp`, hand-editable by
  plan (it is not generated).
- Tests: every test file in the diff is new (`git diff --name-status` shows only 4 modified files, all CMake/
  generate.cpp) - nothing changed from "answered" to "refused", no assertion weakened by the coder. The
  binding_test.cpp verdict-pin rework is manager-mandated (PLAN-UPDATE: structure checks, "not specific verdicts")
  and generalizes the conservative property: every Unknown row is still checked to land on the documented fallback
  even with VMM claimed (binding_test.cpp:91-97).
- No paths outside the repo in code, no secrets, no new `SAGUARO_*` env.
- Commits: one per plan step + one per fix, named paths only, no attribution trailers
  (`git log` trailer grep empty).

## Tests re-run this pass (plan's list only, one at a time, all CPU)

No GPU: no CUDA/HIP test binary run, no engine, no nvidia-smi.

| test | result |
|---|---|
| `ninja scratch/build mem_binding_test gpu_fake_binding_selftest_test` | rc 0 (no work to do - tree unchanged since the pass-10 review's build) |
| `mem_binding_test` (direct) | PASS - 79 checks OK (scratch/review12_binding.log) |
| `gpu_fake_binding_selftest_test` (direct) | PASS - self-test 10/10 on gpu::fake, unpinnable device fails fast, probe -> pointer_table, verdict Unknown (scratch/review12_fakeselftest.log) |
| `tools/check_hip_compat.py` | PASS - rc 0; the `<string>:1 SyntaxWarning` is pre-existing/environmental, the tool is untouched by this diff (scratch/review12_hipcompat.log) |

## GPU work left to the manager (not run here, per the no-GPU rule)

1. The engine's CUDA + HIP builds (`binding_selftest.cpp` in strata_engine, the load line in generate.cpp).
2. The Mac/Metal build + link (binding_selftest.cpp in strata_metal_host beside vmm.cpp).
3. The on-card load-line smoke: `binding CUDA<n>: ...` once per device on stderr; multi-device pin/fail-fast once
   verdicts land.
4. P2.5's CB0 card runs -> REPORT-vmm-remap.md -> fill `kRemapVerdictTable` (binding.hpp:102-113; when a row becomes
   `ok`, update binding_selftest_fake_test.cpp:83-96's Unknown -> pointer_table pin in the same commit - a
   cuda/linux `ok` row + the fake's VMM + passing self-test would make the fake's probe reach `remap`) -> merge P2.5
   and have the bench adopt the shared core, closing F1. The D-025 pointer-table <= 0.5 % A/B rides with it.

## Observations for the manager

- O1: the loop has converged on one manager-act blocker. This is the twelfth pass over an unchanged tree; a
  thirteenth can only reproduce this verdict. Recommend taking the act (F1's (a) or (b)) rather than queueing
  another round.
- O2: the fake-test pin update rides with the table fill (item 4 above) - noted so it is not missed at fill time.

Rules checked: PERF-7 (ref/SPEC-saguaro.md:219 - the load probe + per-device choice implemented; the <= 0.5 %
pointer-table A/B is P2.5/p3-pointer-table's measurement); D-025, ARCH 5.5/20, Q11 (ref/DECISIONS.md,
ref/ARCH-saguaro.md, ref/P3-BREAKDOWN.md entries, not SPEC ids); the brief's plans/arch-next path is absent from
this tree - ref/SPEC-saguaro.md + tools/review_lint.py are present and this review is written to pass the lint.