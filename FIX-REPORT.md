# FIX-REPORT.md - p3-binding-probe, the pass-5 review-fix run's report

Replaces the pass-4 round's report (b1d89fb71c). Answers every REVIEW-RESULT (pass 5, e70eb6ee36, diff
edc1808e66..HEAD) finding: finding -> what changed or why not. No code commit this round: the review found no
new code defects and no nits ("No new code defects this pass"; its only non-finding is a process note for the
manager), and its two FIX-FIRST items are PLAN items 1(b)/2(b) blocked by the same upstream dependency (P2.5),
which this CPU-only job may not close - each blocking claim re-verified independently below, first-hand against
the tree and the git history, not from the prior reviews' or FIX-REPORTs' memory.

## Finding 1 (HIGH, FIX-FIRST): PLAN 1(b) missing - the verdict table ships all `unmeasured`

**NO CHANGE - not fixable in this worktree; the resolution is a manager act (the review says the same).**

Re-verified first-hand this round:

- `REPORT-vmm-remap.md` exists nowhere in the repo or its full history: `git log --all --oneline -- '*REPORT-vmm-remap*'`
  returns 0 commits; no tree file at HEAD matches "remap" (`git ls-tree -r HEAD --name-only | grep -i remap` empty).
- The sibling branch `saguaro/q1-p25-remap-bench` (visible in this repo's history) carries
  `tools/bench/vmm_remap_bench.cu` + `tools/bench/README.md` but no such report; its own
  `REPORT-p25-remap-bench.md` (:106-108, re-read this round via `git show`) calls REPORT-vmm-remap.md "the card
  runs' product, not this worktree run's" - the measurements do not exist yet.
- `ref/P3-BREAKDOWN.md:26` (Q1, re-read): "p3-binding-probe, p3-conv-owned-kv and p3-pointer-table wait for
  REPORT-vmm-remap.md"; `:71` names this job's deliverable as the "compiled per-backend verdict table from
  REPORT-vmm-remap.md" with Deps = **P2.5**; `:196` places the report + bench in P2.5's worktree.

Why not filled with anything today: every row of `kRemapVerdictTable` (binding.hpp:100-111) would have to
invent a measurement. An `ok` row would enable remap on unmeasured hardware - the exact state the all-`unmeasured`
table prevents (`choose()` never returns remap for an unmeasured backend, binding.hpp:145-153, pinned by
binding_test.cpp:61-71/:112-119). The all-`unmeasured` table is the correct conservative stop, and the review
agrees ("the code that landed is correct").

**Resolution (manager), per the review:** run P2.5's card measurements -> produce REPORT-vmm-remap.md -> fill the
`verdict` + `date` rows of `kRemapVerdictTable` and update binding_test.cpp's shipped-table expectations
(binding_test.cpp:61-71, :112-119) in the same commit; or re-scope the plan. Until then no device can remap,
by design. The card runs need GPU cards, which this job may not touch.

## Finding 2 (HIGH, FIX-FIRST): PLAN 2(b) missing - "a header both use"; the bench is not in this worktree

**NO CHANGE - not fixable in this worktree; the resolution is a manager act.**

Re-verified first-hand this round:

- `tools/bench` is not in this worktree: `git ls-tree HEAD tools/` has no bench entry; the bench lives only on
  the unmerged sibling `saguaro/q1-p25-remap-bench` (`git ls-tree saguaro/q1-p25-remap-bench tools/bench/` shows
  `README.md` + `vmm_remap_bench.cu`), so "a header both use" has no second consumer reachable from here.
- The shared core exists for the adoption: `binding_selftest_core.hpp:1-5` names the bench as the intended
  second consumer; the pass-4 report's first-hand read of the sibling's bench (captured-graph replay,
  `--selftest-n`, kernel-side expected checksum - a richer on-card variant than the off-card skeleton) stands,
  so the adoption at P2.5's merge is an integration judgment, not a drop-in; the bench inherits the device pin
  (25f07639cf) and the fail-fast (e09924f3dd) for free.

**Resolution (manager), per the review:** merge P2.5 and have the bench adopt
`binding_selftest_map_checksum_unmap()`, or re-scope. Merging P2.5's 1446-line tool into this int-14b-based
branch is the manager's integration call, not a coder act inside this worktree.

## Process note (review's "Process note (for the manager; nothing in the tree)")

Acknowledged for the manager; nothing in the tree. The plan was dispatched on a base where its binding
dependency could not be satisfied (ref/P3-BREAKDOWN.md:26 Q1 said so before dispatch); this is the fifth review
pass answering the same two blockers, and no further coder or reviewer round inside this worktree can change
the verdict.

## Nits

None. The pass-5 review lists no nits and no new code defects; the three landed fix commits (efb7defe72 Metal
link, 25f07639cf device pin, e09924f3dd fail-fast) were verified by the review and are unchanged here.

## Tests re-run (the plan's list only, one at a time, all CPU; no GPU, no engine, no nvidia-smi)

Build: `scratch/build` up to date at HEAD (rc 0). Logs under `scratch/fix5_*.log`.

| test | result |
|---|---|
| `mem_binding_test` (ctest #8) | **Passed** (0.00 s; verbose: 67 checks OK) |
| `gpu_fake_binding_selftest_test` (ctest #83) | **Passed** (0.97 s; verbose: self-test 10/10 on gpu::fake; unpinnable device fails fast; probe -> pointer_table, verdict unmeasured) |
| `tools/check_hip_compat.py` | **Passed** (rc 0; "every CUDA name and header the HIP build compiles has a mapping..."; the `<string>:1 SyntaxWarning` is pre-existing/environmental - the tool is untouched by this branch) |

## GPU work left to the manager (not run here; listed per the brief)

1. The engine's CUDA + HIP builds: `binding_selftest.cpp` compiles into `strata_engine`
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

Rules checked: PERF-7 (ref/SPEC-saguaro.md:219), D-025 (ref/DECISIONS.md), ARCH 5.5/20 (ref/ARCH-saguaro.md),
Q11 (ref/P3-BREAKDOWN.md) - the binding conformance rules the plan names.

No GPU, no engine, no nvidia-smi; no path outside the worktree; relative paths only; no cd, no git stash, no
git add -A; no sub-agents; no attribution lines.