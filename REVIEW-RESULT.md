# REVIEW-RESULT.md - review of `saguaro/q1-p2-planner` (PLAN-p2-planner.md / REPORT-p2-planner.md)

MERGE-WITH-NITS

Rules checked: CTX-3, CTX-3a, MEM-4, MEM-10, D-007, D-019, D-031, D-033/CTX-8

Reviewed `git diff d252157acece3dc63bfe47a89495773890747577..HEAD` (4 commits a697621b0f, d83d217d29, f0167a1046,
b6db8eb899; 9 files, 1568 insertions, 0 deletions - all additive) against PLAN-p2-planner.md, REPORT-p2-planner.md
and the binding refs (ref/PLAN-migration.md P2 items 8-9, ref/ARCH-saguaro.md 5.2/5.2b/3, ref/SPEC-saguaro.md
CTX-3/CTX-3a/MEM-3/MEM-4/MEM-10, ref/DECISIONS.md D-007/D-019/D-031/D-033). Re-ran the plan's one test module
CPU-only; every figure below is one I reproduced myself, not one I took from the report.

## Findings by severity

### High / Medium

None. No correctness bug found in the arithmetic on any real input: I hand-checked every pinned number in
tests/mem_planner_test.cpp (host capacities incl. the max(4 GiB, 10 %) reserve and the cgroup case, the K/V pool
and window, the even splits, the mul_div limb algebra incl. its wrap detection - the `hi < p11` catch is sound
because `mid_wrap = 1` forces `p11` near its max and a wrapped `hi` then falls below it - the shortfalls, and the
three suggestions' maximality), and re-planned each suggestion one past its bound exactly as the test does.
Monotonicity, which the suggestion binary searches assume, holds: `kv_total`, `kv_window` and all three splits are
non-decreasing in G and context (src/mem/planner.hpp:223-226, 300-302) while every capacity is constant in them.
Both search loops strictly shrink (`mid >= lo + 1`, `hi = mid - 1`), so no infinite loop.

### Low

- L1 - degenerate fixture input reaches a saturated node capacity (display garbage; the verdict does not flip).
  `ram 0` with two or more `node` lines passes parse()'s checks (src/mem/planner.hpp:520-525 rejects only
  node_sum > ram and a device past the node list), and then `node_total` falls back to `ram_bytes` = 0, so
  `mul_div(x, 0, 0)` saturates to `~0ull` (src/mem/planner.hpp:168) and the first node's capacity prints
  18446744073709551615 (I reproduced this: scratch/review-p2-planner/edge3). The verdict stays correctly invalid
  for any nonzero demand because `host_capacity` is 0 and the pinned-total check (src/mem/planner.hpp:335) then
  fails - only a zero-K/V-demand plan could print "valid" over a garbage node line. A `ram == 0` refusal in
  parse() (or a `node_total == 0` guard in core) closes it. Not reachable from the four fixtures or any tested
  path.
- L2 - unbounded products in the core: `kv_total = g * max_context * kv_bytes_per_token` (src/mem/planner.hpp:223)
  and the pair-product `r.g * config.max_context` (src/mem/planner.hpp:407, 585) wrap uint64 on absurd fixture
  values (parse() bounds nothing), which could in principle flip a verdict. Fixture/CLI input only - production
  configs get their bounds from P2a's settings validation (ARCH 4), which does not exist yet; worth a
  max_context/G sanity bound whenever that lands, or a cap in parse().

### Nits

- N1 - the fixtures' `overhead_device 2237241754` is `round(1.4 GiB) + 700 MiB`; the tree's own figures truncate
  (`int(1.4 * 2^30) + 700 * 2^20` = 2237241753, tools/qfn_fit.py:55-56). One byte, immaterial to every verdict;
  the test pins the fixture's value (tests/mem_planner_test.cpp:346). Fine as pinned - noting it so nobody
  "discovers" the byte later.
- N2 - P2's exit (ref/PLAN-migration.md:167-169) names the production report `REPORT-planner-production.md`;
  this run delivers `REPORT-p2-planner.md`, the name PLAN-p2-planner.md gives, and says so explicitly
  (REPORT-p2-planner.md:20-24). The content P2 item 9 / rv-Q4 asks for (each production config valid/invalid with
  numbers) is there and pinned by the table test. Naming/rename is the manager's call, not a missing item.
- N3 - the engine-side `saguaro-<family> --plan` (ref/ARCH-saguaro.md:330) is deferred to P3 with the strata-plan
  precedent cited (REPORT-p2-planner.md:16). Accepted: PLAN-p2-planner.md's own ask is "A pure library ...
  `--plan` prints it", which the `mem-plan` CLI discharges, and the engine binaries need a GPU toolkit to build -
  which this run forbids. Not a required item of this plan, so not FIX-FIRST territory; recorded here so the
  manager sees the deferral was reasoned, not silent.

## Plan conformance (every numbered ask of PLAN-p2-planner.md, and the refs it binds)

1. **Pure library: machine facts (VRAM per card, RAM, NUMA nodes, memory kinds, TTM limit, the Metal limit) + a
   config in; valid/invalid with the numbers per pool (weights, experts, K/V at full context x conversations,
   named overheads as constants until item 2 measures them) out** - DONE, commit `a697621b0f`.
   src/mem/planner.hpp: MachineFacts (devices+node, ram, cgroup, node_bytes, ttm, metal), ModelDemand, PlanConfig
   in; PlanResult (verdict, weights_must, expert_bytes + vram/ram/ssd tiers, kv_total/kv_window/kv_pinned,
   overheads, per-device/per-node/pinned need-vs-have, shortfall, largest term, suggestions) out. No I/O, no
   device, no allocation in the plan itself. The overheads are the named constants of today (1.4 GiB + 700 MiB per
   card on Linux, 3.0 GiB --reserve-gib on Metal), 0 for driver/workspace/graphs/comm until P2 item 2 (D-007,
   MEM-3) - exactly what the plan words ask.
2. **`--plan` prints it; nothing is refused yet** - DONE, commit `d83d217d29`. src/mem/plan_main.cpp: the
   `mem-plan --plan FILE [--json]` CLI prints the table (or the machine-readable form for P3's --update check,
   CTX-8/D-033) and exits 0 valid / 1 invalid / 2 usage - the code is the printed verdict. No admission, engine or
   load-time change anywhere in the diff (0 files under serve/, engines/, tools/ - I checked).
3. **Table tests: the four production configs (mangonel 4xT4 16x1M, mortar 9070 XT 2x1M, Paul P40 2x512K, Mac)
   as fixtures** - DONE, commits `d83d217d29` (tests/fixtures/mem_planner/{mangonel,mortar,paul,mac}.txt, every
   figure cited to its in-tree source) + `f0167a1046` (tests/mem_planner_test.cpp table test pinning each
   fixture's verdict and exact byte counts, plus ARCH 5.2's own three cases and the rule pins).
4. **REPORT-p2-planner.md with each fixture's verdict + numbers, "Rules checked"** - DONE, commit `b6db8eb899`
   (REPORT-p2-planner.md sections 4 and 6). I re-derived every number in section 4 independently (see below) and
   it all reproduces.
5. **No GPU** - DONE. The library is pure arithmetic; the run's tests are CPU-only byte counts. I ran nothing
   GPU-bound either (no engine, no CUDA/HIP binary, no nvidia-smi).

Bound refs, checked item by item:

- ref/PLAN-migration.md P2 item 8 ("pure mem::Planner library + --plan (no admission change yet), with NUMA
  nodes, memory kinds, TTM and the Metal limit (CTX-3a)") - DONE (items 1-2 above). NUMA: per-node capacity and
  the pinned-share check (src/mem/planner.hpp:271-293, 320-331); memory kinds: pinned vs VRAM window vs the TTM
  bound; TTM: src/mem/planner.hpp:295-297; Metal limit: the min-of-three at src/mem/planner.hpp:232-258.
- ref/PLAN-migration.md P2 item 9 / rv-Q4 (the planner report on all four production configs) - DONE as content
  (REPORT-p2-planner.md section 4 + the pinned table test); the exit's file-name difference is nit N2 above.
- ref/ARCH-saguaro.md 5.2's three tests - all three present and passing: the 8 x 1M on a fake 8 GB GPU + 16 GB RAM
  host (tests/mem_planner_test.cpp:118-147, short 75698798592 B, suggestions 1 / 152520 / pair 8 x 152520 each
  pinned maximal by re-planning), the asymmetric two-node host rejected for node 1 (tests/mem_planner_test.cpp:
  149-174), the ROCm TTM 49 GB rejecting 60 GiB of pinned K/V with the without-it control (tests/mem_planner_test.
  cpp:176-195). The valid/invalid shape matches 5.2's formula block, and CTX-3's own example (8 x 1M on 8 GB +
  16 GB invalid) is the first test.
- ref/SPEC-saguaro.md CTX-3 - the guarantee physically exists; invalid with need-vs-have per device/node/kind,
  the largest term and the three suggestions; "host RAM that counts = min(MemTotal, cgroup) - max(4 GiB, 10 %) -
  ram_cap_mib" (src/mem/planner.hpp:263-269, plus host overheads - a superset the fixtures exercise at 0);
  unified one pool counted once minus the OS working set (src/mem/planner.hpp:232-258); swap never counts (never
  read). CTX-3a - per-node check, ROCm pages_limit, Apple min-of-three, all pinned by tests. MEM-4 - the library
  computes `must + guarantee <= capacity` per device/node/kind and prints the guaranteed context x G
  (src/mem/planner.hpp:555); the `- headroom` term and the ledger table are item 2's/items 1-3's, per the plan's
  own "named overheads as constants until item 2 measures them". MEM-10 - the user caps lower capacity
  (src/mem/planner.hpp:268, 308-309), pinned at tests/mem_planner_test.cpp:229-244.
- ref/DECISIONS.md D-019 (the host formula, the 4 GiB floor, the 10 % case, the cgroup case, unified minus the OS
  working set, swap never) - pinned at tests/mem_planner_test.cpp:130, 270-277, 373, 398; D-031 (the vision loan
  counted inside the guarantee) - the seam at src/mem/planner.hpp:93, 313 counted on the lending card, pinned at
  tests/mem_planner_test.cpp:246-254, 0 until MEM-13 as the plan allows; D-033/CTX-8 (valid/invalid with numbers
  on all four configs; the machine-readable form for --update) - section 4 + `--json`.

Nothing the plan requires is missing or deferred by the coder; no test was changed from "answered" to
"refused/fails" (there were no pre-existing tests to change - the diff adds a new module and touches no existing
test), and no assertion is weakened.

## What I verified myself (CPU-only, in this worktree)

- Build: `cmake -B scratch/review-p2-planner/build -G Ninja -DMAYA_BUILD_TESTS=ON -DMAYA_NATIVE_EXPERTS=OFF` rc 0;
  `ninja mem_plan mem_planner_test` rc 0.
- **mem_planner_test: 183 checks OK, rc 0** (direct run), and `ctest -R mem_planner_test` 1/1 - the plan's one
  test module, run one at a time. The report's count matches.
- `g++ -std=c++20 -Wall -Wextra -Werror -Isrc -fsyntax-only` over the header (through a TU - a header with
  `#pragma once` is not its own main file), the CLI and the test: clean, as the report claims.
- `mem-plan` on the four fixtures: mangonel/mortar/Paul exit 0 (valid), the Mac exit 1 (invalid) - outputs under
  scratch/review-p2-planner/*.plan.txt; the three valid ones are byte-identical to the coder's saved outputs
  (scratch/p2-planner/*.plan.txt, which I diffed), and the Mac's every number matches REPORT-p2-planner.md
  section 4 (need 30.87 vs have 25.00 GiB, short 5.87, largest term unified K/V, suggestions 1 / 816708 /
  2 x 816708).
- The fixtures' cited sources exist and say what the fixtures claim: tools/qwen4/models.json:267 (24719106144 B),
  the qwen4 geometry (40 layers, 8 experts/tok, 2048 hidden, 512 moe intermediate, active 3e9, params 35e9) giving
  dense_fraction 1993367040/35e9 and weights_must floor(24719106144 x that) = 1407835755 (I computed it),
  experts 23311270389, the two summing to the GGUF size; tools/qfn_fit.py:24 (KV_BYTES 12672 -> 1056/layer via
  tools/qwen4_fit.py:28, x 10 QSA layers = 10560 B/token), :28 (KV_RESIDENT 32768), :55-56 (ACTIVATIONS_GIB 1.4,
  RESERVE_GIB 700 MiB), :61-64 (the HARDWARE rows: 4x T4 15.0 GiB/251 GiB/peer 2, RX 9070 XT 16.0/96, Tesla P40
  24.0/32, M2 Max 32 GB), :86-88 (SPLIT_PARALLEL's "raised its own to 8" note); docs/METAL.md:36-41, 63, 75
  ("32K to 1M, 1M recommended", "13.3 KB a cell", the 7 GiB macOS allowance, the 13.4 GiB/14.4 GB arena, parallel
  "1 to 3 (default 2)"); docs/RELEASE-CHECKS.md:45 (Paul's Tesla P40); docs/MODELS.md:421 (the UD-Q4_K_XL fit
  row: 4x T4 "VRAM", 9070 XT and P40 "VRAM + RAM" - the report's cross-checks).
- Feature OFF unchanged: `cmake -B scratch/review-p2-planner/build-off -G Ninja -DMAYA_BUILD_TESTS=OFF` configures
  rc 0 and its build.ninja contains zero references to maya_mem_planner/mem_plan/mem_planner_test - with the
  feature off, nothing in the tree changes (the whole diff is additive and the CMake block sits inside
  `if(MAYA_BUILD_TESTS)`).
- Generated files: serve/qfn_engine.py and everything under engines/ and tools/saguaro/ are untouched by the diff
  (0 files) - the generate-from-source rule is not engaged.
- Locks/threads/stdout: the diff introduces no locks, no threads and no concurrent stdout; the CLI is
  single-threaded with one fputs (src/mem/plan_main.cpp:74). Nothing to interleave.
- No paths outside the repo and no secrets in the diff: the fixtures and tests reference in-tree paths only; the
  CLI's fixture path is a user-supplied argument, not a hardcoded location.
- Commits: one per step, named-path adds only (I checked each commit's --name-status: a697621b0f CMakeLists +
  planner.hpp; d83d217d29 CMakeLists + plan_main.cpp + planner.hpp + the 4 fixtures; f0167a1046 CMakeLists +
  planner.hpp + the test; b6db8eb899 the report), no `git add -A` residue, no Co-Authored-By/Claude-Session/
  Assisted-by lines (grepped the bodies).
- The two bugs the report says the later commits flushed out are real fixes visible in the diff: kMiB/kGiB are
  2^20/2^30 with kKiB added (src/mem/planner.hpp:47-49), and the table test gives each fixture its own
  facts/demand/config (tests/mem_planner_test.cpp:325-330, with the comment explaining why).

## GPU tests (left to the manager; none owed to merge this diff)

This diff is a pure CPU library with no runtime consumer, so nothing here needs a card to merge. REPORT-p2-
planner.md section 7 lists the four GPU-bound items that fall due later, for the record: (1) the live production
configs through `mem-plan --plan` on each host (the fixtures are reconstructed from tools/qwen4_fit.py's HARDWARE
table; the live figures may differ - the Mac's context is the one that can change a verdict, open question 1);
(2) P2 item 2's named-overhead measurement replacing the constants (D-007/MEM-3); (3) P3's load-time use and the
GM reconcile; (4) R26's G3 per-node witness on mangonel. I ran none of them and touched no GPU.

## Review process notes

- The brief cites tools/review_lint.py and plans/arch-next/SPEC-saguaro.md; neither exists in this tree (the spec
  lives at ref/SPEC-saguaro.md, untracked). The "Rules checked" line is written above regardless.
- REVIEW-RESULT.md is named by the shared .git/info/exclude (line 42), so the commit uses `git add -f` - the same
  house way the report's own commit used for REPORT-*.md.
- Nothing else was edited or committed; my build outputs and probe programs live under scratch/review-p2-planner/.