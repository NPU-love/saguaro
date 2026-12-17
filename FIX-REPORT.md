# FIX-REPORT.md - the pass-7 review-fix run's report

Replaces the pass-6 round's report (c7fcbdb1b7). Answers every REVIEW-RESULT.md (pass 7, a5969f06eb, diff
edc1808e66..a5969f06eb) finding finding -> what changed or why not. **No code commit this round**: the review
found no new code defects and lists no nits, and its single FIX-FIRST item (F1) is a manager act that no coder
round inside this worktree can close - re-verified first-hand below, not from the prior rounds' memory. The
plan's test list was re-run CPU-only, one at a time, and is green on this state.

## F1 (FIX-FIRST) - PLAN 2(b): "a header both use" - the bench does not adopt the shared core

**NO CHANGE - not fixable in this worktree; resolution is the manager's.** Every blocking claim re-verified
first-hand this round against the tree and the git history:

- The bench is not here: `git ls-tree HEAD tools/bench` is empty, and no vmm-remap bench exists anywhere in
  this worktree's tree (the root `bench/` is a different set of tools - card-1310, card-138, hy4, micro,
  p2p_fetch_probe.cu, results - nothing remap-related; `git ls-tree -r HEAD --name-only | grep -i remap` has
  no tool match).
- The bench lives only on the unmerged sibling `saguaro/q1-p25-remap-bench` (tip 0b014d67b8): its
  `tools/bench/` is README.md + vmm_remap_bench.cu, and `git grep -l binding_selftest
  saguaro/q1-p25-remap-bench -- tools/` = no match - the adoption has not happened on that side either. The
  sibling carries none of this branch's binding work either (`git ls-tree saguaro/q1-p25-remap-bench
  runtime/mem/include/saguaro/mem/` empty), so the two lineages are disjoint there.
- Adoption is an integration judgment, not a drop-in - first-hand read of the sibling's selftest() this round
  (extracted via `git show` to scratch/fix7_sibling_bench.cu, :1144-1239): it is the same
  reserve/map/checksum/unmap skeleton but a richer on-card variant built on the bench's OWN CUDA driver-API
  wrappers (vmm_query/vmm_reserve/vmm_create/vmm_map/vmm_access/vmm_unmap/vmm_release), with a captured graph
  replayed every cycle via cudaGraphLaunch (partial_k + reduce_k), fill_k + a kernel-side expected_checksum,
  a vmm_access check between map and replay, `--selftest-n`-configurable chunk count and a per-iteration pass
  counter. The shared core (binding_selftest_core.hpp:110-162) is built on the engine's strata::core::VmmRange
  API with a fixed kChunks = 4 and a host-side checksum. "Both use" therefore means either the bench links the
  engine's VMM core and gives up its on-card graph replay / access check / configurable n, or the shared core
  is refactored into a superset of both - an integration judgment for the manager at P2.5's merge, exactly as
  F1 says.
- Why not pull the bench in from the sibling instead: (a) it would create a diverged add/add of
  tools/bench/vmm_remap_bench.cu (modified here, untouched there) that conflicts at precisely the P2.5 merge
  the resolution depends on; (b) the bench is GPU-only code that cannot be built or exercised in this
  CPU-only worktree (no card, and the cards are off-limits this round), so any adaptation here would ship
  unverified; (c) the keep-the-rich-variant-vs-unify choice is the manager's, the prior rounds' reports (which
  the manager has read) scoped it as a manager act, and the manager's PLAN-UPDATE responded to 1(b) only - it
  did not direct a merge or a pull-in for 2(b).
- Why not re-scope 2(b) here: re-scoping is a manager act - the manager's own PLAN-UPDATE document, as it did
  for 1(b) on 12-17 03:45. A coder round cannot write that document.
- Current state is the best achievable here, per the review itself ("the header is the single home of the
  loop, which is the best achievable state here"): the shared core exists, is the single home of the loop,
  names the bench as the intended second consumer (binding_selftest_core.hpp:1-17, :95-97), and already
  carries the device pin (25f07639cf) + fail-fast (e09924f3dd) that the bench inherits for free at adoption;
  the engine's self-test (binding_selftest.cpp) and its CPU test (binding_selftest_fake_test.cpp) use it
  today.
- **Resolution (manager), spelled out:** merge P2.5 and have the bench adopt
  `binding_selftest_map_checksum_unmap()` (deciding what happens to the richer on-card steps - graph replay,
  vmm_access, --selftest-n - which the shared core does not cover), or re-scope 2(b) as it re-scoped 1(b).

## Nits

None - the pass-7 review lists no nits ("Code review - no new defects found"). Nothing cheap to fix in the
tree: O2 below is an instruction for a future commit (the manager's post-CB0 table fill), not a current one.

## Observations for the manager (nothing in the tree - acknowledged)

- **O1 (the loop has converged):** acknowledged. The single remaining blocker is closable only at P2.5's merge
  or by re-scope; the recommendation stands - take the manager act rather than queue another coder/reviewer
  round. This round added no code change for that reason.
- **O2 (the fake-test pin must move with the fill):** confirmed. When the manager fills the verdict rows from
  REPORT-vmm-remap.md after CB0, binding_selftest_fake_test.cpp's "verdict is Unknown -> probe ->
  pointer_table / self-test dormant" pin (binding_selftest_fake_test.cpp:83-96) must be updated in the same
  commit - with a cuda/linux `ok` row + the fake's VMM + its passing self-test the fake's probe would reach
  `remap`. binding_test.cpp's structure checks survive the fill by design (verified this round: the Unknown-
  conditional checks skip an `ok` row, and the truth-table section pins that corner explicitly). The pass-6
  FIX-REPORT lists the same obligation; nothing new to add.

## Plan conformance state (after this round)

Every PLAN item is done except 2(b)'s second half: 1 (`binding.hpp` enum + `choose()`, 2eba1e8b7a/d594673dd0),
1(a) (VMM gate, binding.hpp:137 + vmm.cpp:96-132), 1(b) (graded DONE against the manager's PLAN-UPDATE text
per its own instruction - d594673dd0: all five rows Unknown + "not measured" (binding.hpp:102-113), the
TODO-free note naming REPORT-vmm-remap.md as the CB0 fill source (binding.hpp:79-85), structure checks
(binding_test.cpp:72-100)), 1(c) (self-test gate, binding.hpp:157-164), 1 fallback (pointer_table/copy per Q11),
2 (the off-card self-test, f8407d94f3/d594673dd0 - the captured-graph replay + D-025 stall check are ARCH 20's
on-card items, with the bench / the manager's CB1 list), 2(b) **missing - the bench half happens at P2.5's
merge (F1 above)**, 3 (the per-device load line, dd423717c1 - generate.cpp:8630-8646, nothing consumes the
choice), 3 tests (binding_test.cpp + binding_selftest_fake_test.cpp), the run list (below), and the REPORT
(de8b9a1c2f). No test changed from passing to failing this round; none weakened by the coder at any point (the
pass-7 review weighed the d594673dd0 pin changes against the weakened-assertion rule and accepted them as
manager-mandated).

## Tests re-run this round (the plan's list only, one at a time, all CPU - no GPU, no engine, no nvidia-smi)

| test | result |
|---|---|
| build (scratch/build, both test targets, ninja) | up to date, rc 0 - no work to do, the tree is unchanged since the pass-7 review's build (scratch/fix7_build.log) |
| `mem_binding_test` (direct) | **PASS** - 79 checks OK (scratch/fix7_binding_test.log) |
| `gpu_fake_binding_selftest_test` (direct) | **PASS** - self-test 10/10 on gpu::fake, unpinnable device fails fast, probe -> pointer_table, verdict Unknown (scratch/fix7_selftest_test.log) |
| `tools/check_hip_compat.py` | **PASS** - rc 0; the `<string>:1 SyntaxWarning` is pre-existing/environmental (the tool is untouched by this branch's diff) (scratch/fix7_hip_compat.log) |

## GPU work left to the manager (unchanged from the review's list)

1. The engine's CUDA + HIP builds (`binding_selftest.cpp` in `strata_engine` + the load line in generate.cpp -
   neither compiles on this CPU-only box; the fake-compat runs are proxies, not substitutes).
2. The Mac/Metal build + link (`binding_selftest.cpp` joined `strata_metal_host`, metal/CMakeLists.txt:139-142).
3. The on-card load line: `saguaro generate: binding CUDA<n>: ...` once per device with the expected binding
   (today `pointer_table` on CUDA/HIP Linux, `copy` on Metal/Windows, every reason naming the Unknown verdict)
   and the self-test not running while the table is Unknown; the multi-device pin/fail-fast smoke once verdicts
   land.
4. P2.5's CB0 card runs -> REPORT-vmm-remap.md -> fill `kRemapVerdictTable`'s verdict + date rows (updating
   binding_selftest_fake_test.cpp's Unknown pin in the same commit, per O2); merge P2.5 and have the bench adopt
   `binding_selftest_map_checksum_unmap` - which closes 2(b) (F1). The D-025 pointer-table <= 0.5 % A/B rides
   with it.

Rules checked: PERF-7 (ref/SPEC-saguaro.md:219 - unchanged this round; the load probe names the binding per
device, remap gated on VMM + verdict + self-test, fallback per Q11), D-025, ARCH 5.5/20, Q11 (DECISIONS/ARCH
entries, checked as plan references as in prior rounds). No code changed, so no new rule surface.

Conventions for this run: no code edited - the only file written and committed is this report (replacing the
pass-6 round's); no GPU, no engine, no nvidia-smi; no path outside the worktree (the sibling bench was read via
git object reads into scratch/fix7_sibling_bench.cu); relative paths only; no cd, no git stash, no git add -A;
no sub-agents; no questions asked; no attribution lines.