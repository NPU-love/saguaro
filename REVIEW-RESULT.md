# REVIEW-RESULT.md - p3-binding-probe review (pass 7), read-only

VERDICT: FIX-FIRST

Scope: `git diff edc1808e662446bf343af2cc2e0230237ed56eed..HEAD` (HEAD `c7fcbdb1b7`; 13 files, +1154/-2) against
`PLAN-p3-binding-probe.md`, `REPORT-p3-binding-probe.md`, the fix runs' `FIX-REPORT.md`, and the manager's binding
`PLAN-UPDATE-manager-remap-verdicts.md` (12-17 03:45 PST, in the worktree, untracked) which re-scopes PLAN item 1(b)
and says "Reviewers: grade 1(b) against THIS text" - graded per that instruction. Every blocking claim below was
re-verified first-hand against the tree and git history this pass, not from prior reviews' memory; the plan's test
list re-run CPU-only, one at a time. No GPU, no engine, no nvidia-smi.

## Plan conformance

| PLAN item | required | status |
|---|---|---|
| 1 | `runtime/mem/include/saguaro/mem/binding.hpp`: `enum class Binding { remap, pointer_table, copy }` + `choose(device facts, verdict, selftest)` | done (`2eba1e8b7a`, reworked by `d594673dd0`; binding.hpp:29-33, :132-167) |
| 1(a) | remap only if VMM supported (CU_DEVICE_ATTRIBUTE_VIRTUAL_MEMORY_MANAGEMENT_SUPPORTED / HIP equivalent; QFN's vmm_available) | done (binding.hpp:137; `vmm_available` -> `dev_info` queries the attribute under `std::call_once` and caches, engines/qfn/src/core/vmm.cpp:96-132 - re-read this pass) |
| 1(b) | originally "copy the verdicts from REPORT-vmm-remap.md into one table, with its date"; **re-scoped by the manager's PLAN-UPDATE for 1(b) only**: table ships every backend/OS row = Unknown, date "not measured", Unknown treated as the conservative path; binding_test.cpp checks the table's STRUCTURE not specific verdicts; a TODO-free note names REPORT-vmm-remap.md as the fill source after CB0 | done (`d594673dd0`, graded against the PLAN-UPDATE text per its own instruction): all five rows `RemapVerdict::unknown` + "not measured" (binding.hpp:102-113), Unknown never remaps (binding.hpp:147-154), structure checks (binding_test.cpp:72-100), TODO-free note (binding.hpp:79-85, :100-101; `grep -rn TODO runtime/mem/` = no match). The original blocker is re-verified: REPORT-vmm-remap.md exists nowhere (`git log --all -- '*REPORT-vmm-remap*' '*vmm_remap*'` matches only the sibling branch's bench commits; no tree file; `tools/bench/` not in this worktree) |
| 1(c) | remap only if the self-test passes | done (binding.hpp:157-164) |
| 1 fallback | otherwise pointer_table where the backend has that path, else copy (Metal, Windows: copy-into-slot; Q11) | done (binding.hpp:124-127, :136-164; pinned by binding_test.cpp:65-70, :121-139) |
| 2 | `runtime/mem/src/binding_selftest.cpp`: the 10-iteration map / graph replay checksum / unmap test | done for the off-card half (`f8407d94f3`, wording-follow `d594673dd0`; binding_selftest.cpp:17-28 on the shared core binding_selftest_core.hpp:110-162; runs on gpu::fake, 10/10 cycles, re-run this pass). The "graph replay" step is a read-back off-card (no graph capture exists on gpu::fake - the report's open question 3, accepted since pass 4); the captured-graph replay + D-025 stall check are ARCH 20's on-card items and live with the bench / the manager's CB1 list |
| 2b | ...sharing the bench's core (**move the shared code into a header both use** rather than copy it) | **missing** - the shared core header exists (binding_selftest_core.hpp:1-17 names the bench as the intended second consumer), but "both use" has no second consumer reachable from here: `tools/bench/vmm_remap_bench.cu` is not in this worktree (re-verified: `git ls-tree HEAD tools/bench` empty; the bench lives only on the unmerged sibling `saguaro/q1-p25-remap-bench`, `git ls-tree saguaro/q1-p25-remap-bench tools/bench/` = README.md + vmm_remap_bench.cu), and that bench has **0** references to `binding_selftest` (re-verified: `git grep -l binding_selftest saguaro/q1-p25-remap-bench -- tools/` = no match). The PLAN-UPDATE overrides **1(b) only** ("this overrides the brief for 1(b) only"), so 2(b) stands as written; the coder's FIX-REPORT marks it not-fixable-here / merge-time - which per the brief's binding rule is missing, never MERGE / MERGE-WITH-NITS |
| 3 | call it once per device at QFN load, one line `binding CUDA<n>: remap\|pointer_table\|copy (why)`; nothing uses the result yet | done (`dd423717c1`; generate.cpp:8630-8646 - one stderr line per visible device, nothing consumes the choice) |
| 3 tests | `choose()` truth table on CPU; the self-test runs on gpu::fake | done (binding_test.cpp - 79 checks OK this pass; binding_selftest_fake_test.cpp incl. the fail-fast pin path - PASS this pass) |
| run list | Run ONLY: the new tests, tools/check_hip_compat.py | done (re-run this pass, one at a time, all CPU - see below) |
| report | REPORT with "Rules checked" (PERF-7, D-025) + the GPU smoke left to the manager (CB1) | done (`de8b9a1c2f`, REPORT-p3-binding-probe.md:101-138) |

One required PLAN item - 2(b) - is **missing**. Per the brief's binding conformance rule (Ken 12-15) that is
FIX-FIRST whatever the reason given, and the reason is real: it is blocked by P2.5's merge, whose bench and card
runs this CPU-only job may not do. The round's other open blocker (1(b)) is now **closed** by the manager's own
re-scope + `d594673dd0`, so this is the first pass with a single remaining blocker, and it is a manager act, not a
coder act (spelled out in F1 below).

## Findings

### FIX-FIRST (plan conformance - manager resolution required)

**F1. PLAN 2(b): "a header both use" - the bench does not (and cannot) adopt the shared core in this worktree.**
`runtime/mem/include/saguaro/mem/binding_selftest_core.hpp:1-17` declares the intent; the second consumer does not
exist here (all re-verified first-hand this pass: no `tools/bench` in HEAD's tree, the sibling branch's bench has 0
`binding_selftest` references, and the PLAN-UPDATE explicitly leaves 2(b) standing). The adoption happens at P2.5's
merge - an integration judgment for the manager (the sibling bench's selftest() is a richer on-card variant per the
pass-4 first-hand read: captured-graph replay, `--selftest-n`, kernel-side expected checksum), and the bench would
inherit the device pin (`25f07639cf`) + fail-fast (`e09924f3dd`) for free. Until then the header is the single home
of the loop, which is the best achievable state here; the item as written ("both use") is nonetheless not done, so
the verdict is FIX-FIRST per the brief. Resolution (manager): merge P2.5 and have the bench adopt
`binding_selftest_map_checksum_unmap()`, or re-scope 2(b) as it re-scoped 1(b). No further coder or reviewer round
inside this worktree can close it (seventh pass; see O1).

### Plan-UPDATE conformance check (1(b), graded against the override's text)

- Bullet (i) - table ships every row Unknown / "not measured", Unknown = the conservative path: done
  (binding.hpp:86-118, :147-154; `choose()`'s logic untouched - still never `remap` unless `verdict == ok` + VMM +
  self-test, binding.hpp:132-167).
- Bullet (ii) - binding_test.cpp checks STRUCTURE not specific verdicts: done (binding_test.cpp:72-100 - exactly one
  row per known pair, none outside, lookup reads each row's own verdict, unlisted pair reads unknown, every Unknown
  row lands on the documented fallback even with VMM claimed).
- Bullet (iii) - TODO-free note naming REPORT-vmm-remap.md as the fill source after CB0: done (binding.hpp:79-85;
  no TODO token under runtime/mem).

Note on the brief's "weakened assertion" rule: `d594673dd0` removed the old specific-verdict pins ("every row is
unmeasured", the "shipped table: no backend remaps" sweep). That is **not** a coder weakening - the manager's
binding PLAN-UPDATE mandates structure checks "not specific verdicts" precisely so the checks keep holding when the
rows are filled after CB0 - and the conservative property is still pinned, generalized: every Unknown row is checked
to land on the documented fallback even with VMM claimed (binding_test.cpp:91-97), so with all five rows Unknown the
"no backend remaps on the shipped table" property still holds under test. No test changed from passing to failing;
both suites pass on this state. Flagging it here so the manager sees it was weighed against that rule.

### Code review - no new defects found

- `choose()` encodes ARCH 5.5's three conditions (VMM + verdict + self-test) and Q11's matrix exactly
  (binding.hpp:132-167); the truth table pins every corner including the Windows-CUDA-measured-ok -> remap corner
  (binding_test.cpp:136-139) and the optional `why` out-parameter (:141-143).
- No leak on a mid-cycle failure: `~VmmRange` calls `release()` on every exit path
  (engines/qfn/include/strata/core/vmm.hpp:52), so the window's chunks are given back even when `selftest_cycle`
  fails (binding_selftest_core.hpp:154-158 returns without an explicit release); the success path releases at
  :160.
- The device pin fails fast with a naming reason before any cycle when it cannot be taken
  (binding_selftest_core.hpp:116-137), and the CPU test drives that path via the fake's one-device shape
  (binding_selftest_fake_test.cpp:48-70: fails, 0 cycles, reason names pin + device 1, current device untouched).
  All three compat layers provide `cudaGetDevice`/`cudaSetDevice`/`cudaGetDeviceCount` (re-verified line numbers:
  fake src/gpu/fake/compat/cuda_runtime.h:71-73, HIP include/maya/hip_compat/cuda_runtime.h:132-134/:182, Metal
  engines/qfn/metal/include/metal_compat/cuda_runtime.h:68-69).
- Metal link (fix `efb7defe72`): `binding_selftest.cpp` joins `strata_metal_host` beside `${S}/core/vmm.cpp`
  (engines/qfn/metal/CMakeLists.txt:139-142, vmm.cpp at :117), whose no-VMM stubs make the probe answer `copy`
  (vmm.cpp:461). CUDA/HIP: it joins `strata_engine` (engines/qfn/CMakeLists.txt:1000-1001).
- Feature-OFF behaviour unchanged: nothing consumes the chosen binding; the all-Unknown table never remaps; the
  self-test stays dormant while the verdict is Unknown (binding_selftest.cpp:41-45); `binding_probe`'s
  fact-gathering is read-only (`vmm_available` -> `dev_info` queries one device attribute under `std::call_once` and
  caches, vmm.cpp:96-132); the only load change is the required one-line-per-device stderr output
  (generate.cpp:8636-8646), so the stdout protocol is untouched. No locks added (none in the new code; the only
  synchronization is vmm.cpp's pre-existing `std::call_once`), no threads, no nested acquire of a non-reentrant
  lock, no stdout line interleaving (the load line goes to stderr, sequentially, in the load loop).
- Generated file rule: `serve/qfn_engine.py`, `serve/server.py`, `tools/saguaro/extract_qfn_engine.py` all 0-line
  diffs (re-verified: `git diff --stat` over the three = empty); no extraction step applies.
- Tests really exercise the change: both test files are new (`git diff --name-status`: all `A`); the fake test
  compiles the engine's actual `binding_selftest.cpp` + `vmm.cpp` against the fake's compat shim, so the very loop
  the load runs on a card runs in CI on CPU.
- No paths outside the repo in the added code, no secrets, no new `SAGUARO_*` env (re-verified: grep over the diff's
  added lines for /data, /tmp, /opt, /home, password, secret, token, api-key = no match).
- Commits: one per numbered step (`2eba1e8b7a`, `f8407d94f3`, `dd423717c1`) + named-path review fixes
  (`efb7defe72`, `25f07639cf`, `e09924f3dd`, `d594673dd0`) + reports; no attribution trailers
  (`git log edc1808e66..HEAD` trailer grep empty).

### Observations for the manager (nothing in the tree)

- **O1 (process - the loop has converged).** The plan was dispatched on a base where its binding dependency
  (REPORT-vmm-remap.md, P2.5) could not be satisfied. The manager has now acted once (the 12-17 PLAN-UPDATE closed
  1(b) inside this worktree). One blocker remains - 2(b) - and it is closable only at P2.5's merge or by re-scope.
  I recommend the manager take that act rather than queue another coder/reviewer round.
- **O2.** When the manager fills the verdict rows after CB0, `binding_selftest_fake_test.cpp`'s
  "verdict is Unknown -> probe -> pointer_table" pin (binding_selftest_fake_test.cpp:83-96) must be updated in the
  same commit: with a cuda/linux row `ok` + the fake's VMM + its passing self-test, the fake's probe would reach
  `remap`. binding_test.cpp's structure checks survive the fill by design. (FIX-REPORT lists this too; confirmed.)

## Tests re-run this pass (the plan's list only, one at a time, all CPU)

| test | result |
|---|---|
| build (scratch/build, both test targets, ninja) | up to date, rc 0 (scratch/review7_build.log) |
| `mem_binding_test` (ctest #8) | **PASS** - direct run 79 checks OK (scratch/review7_binding_test.log, scratch/review7_binding_test_direct.log) |
| `gpu_fake_binding_selftest_test` (ctest #83) | **PASS** - direct run: self-test 10/10 on gpu::fake, unpinnable device fails fast, probe -> pointer_table, verdict Unknown (scratch/review7_selftest_test.log, scratch/review7_selftest_test_direct.log) |
| `tools/check_hip_compat.py` | **PASS** - rc 0; the `<string>:1 SyntaxWarning` is pre-existing/environmental (the tool is untouched by this diff) (scratch/review7_hip_compat.log) |

## GPU work left to the manager (unchanged from the coder's + FIX-REPORT's list)

1. The engine's CUDA + HIP builds (`binding_selftest.cpp` in `strata_engine` + the load line in generate.cpp -
   neither compiles on this CPU-only box; the fake-compat runs are proxies, not substitutes).
2. The Mac/Metal build + link (`binding_selftest.cpp` joined `strata_metal_host`, metal/CMakeLists.txt:139-142).
3. The on-card load line: `saguaro generate: binding CUDA<n>: ...` once per device with the expected binding (today
   `pointer_table` on CUDA/HIP Linux, `copy` on Metal/Windows, every reason naming the Unknown verdict) and the
   self-test not running while the table is Unknown; the multi-device pin/fail-fast smoke once verdicts land.
4. P2.5's CB0 card runs -> REPORT-vmm-remap.md -> fill `kRemapVerdictTable`'s verdict + date rows (updating
   binding_selftest_fake_test.cpp's Unknown pin in the same commit, per O2); merge P2.5 and have the bench adopt
   `binding_selftest_map_checksum_unmap` - which closes 2(b). The D-025 pointer-table <= 0.5 % A/B rides with it.

Rules checked: PERF-7 (ref/SPEC-saguaro.md:219 - the load probe names the binding per device, remap gated on VMM +
verdict + self-test, fallback per Q11; the <= 0.5 % pointer-table A/B is P2.5/p3-pointer-table's measurement, not
this job's). D-025, ARCH 5.5/20 and Q11 are DECISIONS/ARCH entries, not SPEC ids - checked as plan references
(ref/DECISIONS.md, ref/ARCH-saguaro.md, ref/P3-BREAKDOWN.md Q11 + ref/DECISIONS-ken-p3.md). The brief's
plans/arch-next/SPEC-saguaro.md path is absent from this tree; ref/SPEC-saguaro.md is the SPEC here and
tools/review_lint.py passes this review.

Conventions for this run: read-only review - REVIEW-RESULT.md is the only file written and committed; no code
edited; no GPU, no engine, no nvidia-smi; no path outside the worktree (logs under scratch/); relative paths only;
no cd, no git stash, no git add -A; no sub-agents; no questions asked; no attribution lines.