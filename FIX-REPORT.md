# FIX-REPORT.md - p3-binding-probe, the pass-6 review-fix run's report

Replaces the pass-5 round's report (88c469e386). Answers every REVIEW-RESULT (pass 6, 53796b65ec, diff
edc1808e66..HEAD) finding: finding -> what changed or why not. The round's turning point: the manager dropped
`PLAN-UPDATE-manager-remap-verdicts.md` into the worktree (manager, 12-17 03:45 PST; untracked + excluded by the
house `PLAN-*.md` rule, like `PLAN-p3-binding-probe.md` and `REVIEW-BRIEF.md`), which **re-scopes item 1(b)** and
says "Reviewers: grade 1(b) against THIS text". It overrides the brief **for 1(b) only** - so F1 is now closable
inside this worktree and is closed below; 2(b) stands, and F2 remains what the review says it is: a manager act.

## The manager's plan update (the spec this round implements for 1(b))

REPORT-vmm-remap.md is the product of P2.5's CB0 card runs (~40 min a host on mangonel / Paul's P40 / mortar),
which the manager runs later; no coder round can produce it. So 1(b) is now: (i) `kRemapVerdictTable` ships with
every backend/OS row = Unknown, date "not measured", and the probe treats Unknown as the conservative path (the
documented fallback, never remap-by-assumption); (ii) binding_test.cpp checks the table's STRUCTURE (one row per
backend/OS the build knows, no duplicates, Unknown handled as conservative), not specific verdicts; (iii) a
TODO-free note in the header names REPORT-vmm-remap.md as the source the manager fills the rows from after CB0.
"With that, item 1(b) is complete for this job."

## Finding F1 (FIX-FIRST, PLAN 1(b)): FIXED - commit d594673dd0

The blocker behind the old FIX-FIRST is re-verified first-hand this round: REPORT-vmm-remap.md exists nowhere -
`git log --all -- '*REPORT-vmm-remap*'` = 0 commits, no tree file at HEAD matches "remap", and the sibling
`saguaro/q1-p25-remap-bench` carries `tools/bench/vmm_remap_bench.cu` + `REPORT-p25-remap-bench.md` but no such
report. That is exactly why the override ships Unknown rows instead of copied verdicts, and this round implements
the override bullet by bullet:

- **(i) the table** (`runtime/mem/include/saguaro/mem/binding.hpp`): `RemapVerdict::unmeasured` renamed to
  `RemapVerdict::unknown` - the override's "Unknown" verdict, spelled C++-style - across binding.hpp,
  binding_selftest.hpp's `BindingProbe` default, binding_test.cpp and binding_selftest_fake_test.cpp; all five
  rows' `date` changed from "pending"/"n/a" to **"not measured"**; `remap_verdict_for()`'s unlisted-pair default
  reads `unknown`; the Unknown `why`-string now reads "P2.5 verdict unknown; pointer table until measured" (the
  substring binding_test pins, "until measured", kept). **choose()'s logic is untouched**: it still never returns
  remap unless verdict == ok + VMM supported + self-test passed - the probe already treated the shipped verdict as
  the conservative path (pointer_table where the backend has that path, else copy), which is the override's
  "never remap-by-assumption".
- **(iii) the TODO-free note** (binding.hpp, above the enum + above the table): names REPORT-vmm-remap.md as the
  source the manager fills the verdict + date rows from after P2.5's CB0 card runs, states that every row ships
  Unknown ("not measured") until then, and documents Unknown-as-conservative-path. Verified TODO-free: no "TODO"
  token anywhere under runtime/mem (grep).
- **(ii) the test** (`runtime/mem/tests/binding_test.cpp`): the shipped-table section now checks STRUCTURE, not
  specific verdicts - exactly one row per backend/OS the build knows (cuda/hip x linux+windows, metal/macos - the
  pairs the table is keyed by, ARCH 20's cards + Q11), no rows outside those pairs, `remap_verdict_for()` reads
  each row's own verdict, an unlisted pair reads `unknown` (the lookup's defensive default), and every row whose
  verdict is Unknown lands on the documented fallback (pointer_table where the backend has that path, else copy)
  with a reason, even with VMM claimed. The old specific-verdict pins ("every verdict row is unmeasured", the
  per-pair `== unmeasured` checks, and the "shipped table: no backend remaps" sweep) are **gone by design** - the
  override asks for structure checks so the test **keeps holding when the manager fills the rows after CB0** (a
  row turned `ok` is simply skipped by the Unknown-conditional check; its behavior stays pinned by the explicit
  truth-table section, which is unchanged apart from the rename + labels).
- The rename ripple: `binding_selftest_fake_test.cpp` keeps pinning the shipped state (probe -> pointer_table,
  verdict Unknown, self-test dormant) with the new name + wording; `binding_selftest.cpp` /
  `binding_selftest_core.hpp` comments follow the Unknown/CB0 wording. No behavior change in either.

## Finding F2 (FIX-FIRST, PLAN 2(b)): NO CHANGE - not fixable in this worktree; the resolution is a manager act

Re-verified first-hand this round:

- `tools/bench` is not in this worktree: `git ls-tree HEAD tools/bench` is empty. The bench lives only on the
  unmerged sibling `saguaro/q1-p25-remap-bench` (`git ls-tree saguaro/q1-p25-remap-bench tools/bench/` shows
  `README.md` + `vmm_remap_bench.cu`), and that bench has **0** references to `binding_selftest`
  (`git show saguaro/q1-p25-remap-bench:tools/bench/vmm_remap_bench.cu | grep -c binding_selftest` = 0) - the
  adoption has not happened on the sibling side either. "A header both use" has no second consumer reachable from
  here.
- The plan update overrides **1(b) only**, so 2(b) stands as written - and its remaining half (the bench adopting
  `binding_selftest_core.hpp`) happens at P2.5's merge: an integration judgment, not a coder act (the pass-4
  first-hand read stands - the sibling bench's selftest() is a richer on-card variant: captured-graph replay
  fill_k/partial_k/reduce_k, --selftest-n, kernel-side expected checksum). The shared core
  (binding_selftest_core.hpp:1-17) already names the bench as the intended second consumer, and the bench will
  inherit the device pin (25f07639cf) + fail-fast (e09924f3dd) for free at adoption.

**Resolution (manager), unchanged:** merge P2.5 and have the bench adopt `binding_selftest_map_checksum_unmap()`,
or re-scope. Nothing further inside this worktree can close it (the review agrees - sixth pass on this blocker).

## Process note (review's O1)

Acknowledged - and the manager has now acted on it: the PLAN-UPDATE (12-17) re-scopes 1(b) precisely so a coder
round can close it, which this round does (F1 above). 2(b) remains a merge-time act. Nothing in the tree for O1.

## Nits

None - the pass-6 review lists no nits and found no new code defects ("Code review - no new defects found").

## Tests re-run (the plan's list only, one at a time, all CPU; no GPU, no engine, no nvidia-smi)

Build: `ninja -C scratch/build mem_binding_test gpu_fake_binding_selftest_test` rc 0 (scratch/fix6_build.log).
Logs under `scratch/fix6_*.log`.

| test | result |
|---|---|
| `mem_binding_test` | **PASS** - direct run: 79 checks OK (scratch/fix6_binding_test.log) |
| `gpu_fake_binding_selftest_test` | **PASS** - self-test 10/10 on gpu::fake; unpinnable device fails fast; probe -> pointer_table, verdict Unknown (scratch/fix6_selftest_test.log) |
| `tools/check_hip_compat.py` | **PASS** - rc 0; "every CUDA name and header the HIP build compiles has a mapping..."; the `<string>:1 SyntaxWarning` is pre-existing/environmental - the tool is untouched by this branch (scratch/fix6_hip_compat.log) |

## GPU work left to the manager (not run here; listed per the brief)

1. The engine's CUDA + HIP builds: `binding_selftest.cpp` compiles into `strata_engine` and `generate.cpp`
   carries the load line; neither is compiled on this CPU-only box. Build and confirm the TU + load line compile
   and link.
2. The Mac/Metal build + link: `binding_selftest.cpp` joins `strata_metal_host`
   (engines/qfn/metal/CMakeLists.txt:139-142); the syntax-only proxies passed, the real build is the manager's.
3. The on-card load-line smoke: start the engine on a card, confirm `saguaro generate: binding CUDA<n>: ...`
   prints once per device (today: `pointer_table` on CUDA/HIP Linux, `copy` on Metal/Windows, every reason naming
   the Unknown verdict) and that the self-test does not run while the table is Unknown; once verdicts land, the
   multi-device pin/fail-fast path.
4. P2.5's CB0 card runs -> REPORT-vmm-remap.md -> fill `kRemapVerdictTable`'s verdict + date rows. binding_test
   's structure checks **survive the fill by design** (that was the point of the rework); the fill commit must
   also update `binding_selftest_fake_test.cpp`'s "verdict is Unknown -> pointer_table" pin in the same commit -
   with a cuda/linux row `ok` + the fake's VMM + its passing self-test, the fake's probe would reach `remap`.
   Then merge P2.5 and have the bench adopt `binding_selftest_map_checksum_unmap` (closes 2(b)). The D-025
   pointer-table <= 0.5 % A/B rides with it.

Rules checked: PERF-7 (ref/SPEC-saguaro.md:219), D-025 (ref/DECISIONS.md), ARCH 5.5/20 (ref/ARCH-saguaro.md),
Q11 (ref/P3-BREAKDOWN.md) - the binding conformance rules the plan names; 1(b) graded against the manager's
PLAN-UPDATE text, per its own instruction.

No GPU, no engine, no nvidia-smi; no path outside the worktree; relative paths only; no cd, no git stash, no
git add -A; no sub-agents; no questions asked; no attribution lines.