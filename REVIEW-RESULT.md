# REVIEW-RESULT.md - review of `saguaro/q1-p2-planner-report` (PLAN-p2-planner-report.md / REPORT-p2-planner-report.md / REPORT-p2-planner-production.md)

MERGE-WITH-NITS

Rules checked: CTX-3, CTX-3a, MEM-4, D-019, D-033/CTX-8 (ref/SPEC-saguaro.md - plans/arch-next/SPEC-saguaro.md and tools/review_lint.py are absent from this tree, as the prior review found), plus ref/DECISIONS-ken-p3.md's CHANGE (over-allocated = flagged, not refused) as binding.

Reviewed `git diff 1ac682b9f68398159d487f4fb04e54a0c98b3178..HEAD` (4 commits: 6a54e4d650 the reservation fix +
unit checks, 76989e423e the live fixtures + the table test's pins, 9ef95b3b18 REPORT-p2-planner-production.md,
6a4f4f7c4b REPORT-p2-planner-report.md; 9 files, +713/-97) against PLAN-p2-planner-report.md, both reports and the
binding refs (ref/PLAN-migration.md P2 item 9 + its exit, ref/DECISIONS-ken-p3.md's CHANGE, ref/SPEC-saguaro.md
CTX-3/CTX-3a/MEM-4/D-033/CTX-8). Re-ran the plan's one test module CPU-only and reproduced every figure below
myself, not one I took from the report.

## Findings by severity

### High / Medium

None. No correctness bug found in the change. The new pool formula (src/mem/planner.hpp:233-238: `kv_slots =
G + kv_slot_slack`, `kv_cells = max_context + kv_cell_slack`, `kv_total = slots x cells x bytes`, the window
capped at the slot's cells and scaled with the slots) I hand-checked on every fixture and unit case - all the
pinned products reproduce (mangonel 17 x 1048576 x 11616 = 207064399872, mortar 36540776448, Paul 18270388224 =
the plan's 17.02 GiB, the Mac 3 x 524416 x 15636 = 24599305728 = 24.60 GB, the 473447/473448 suggestion bound
and the 15636 B/cell derivation 24.6e9/(3 x 524416) floored, with the report's 15604-15668 band and its
verdict-invariance across it). Monotonicity in G and context - which the suggestion binary searches assume -
still holds (kv_slots and kv_cells are non-decreasing in G and context, the capacities constant), both search
loops still strictly shrink, and the unified path (src/mem/planner.hpp:253) and the per-node/pinned splits
(src/mem/planner.hpp:312-334) consume the new pools consistently. The feature-OFF behaviour is byte-identical:
both keys default to 0 (src/mem/planner.hpp:91-94), every pre-existing check - all 183 of them, unchanged by the
diff - still passes through the new formula at slack 0, and the base CLI's four fixture outputs reproduce
byte-identical (below). The engine citations check out against the tree: generate.cpp:6977-6978 (the batch
sessions carved like the main one), window.cpp:1892-1894 (every slot's K/V at --max-context; past the cap it
grows anyway), window.cpp:762 (`MAXC_ = max(4096, (max_cells + 64) / 4 * 4 + 64)` - +128 cells at both 512K and
1M), window.cpp:1907-1910 (the load line the Mac's note is), kv_ctx_guarantee.hpp:30-31 (reserved vs backed) and
:49-52 (the growth rule; the report's ":49-50" points at that comment block), generate.cpp:7647-7654 (the CUDA
K/V line the section-8 assumption rests on). The live-config claims in the fixture headers match the manager's
copy: mangonel-config.json carries --max-context 1048576, --kv int8, --kv-resident 32768, --vram-reserve-mib
512, --mtp, "parallel": 16, "gpu": [0,1,2,3], "layer_split": "11,22,33", written 2026-12-05. No locks, no
threads, no stdout interleaving introduced (the planner is pure arithmetic; the CLI is untouched);
serve/qfn_engine.py and everything under engines/ and tools/ are untouched by the diff (0 files - I checked the
name list); no paths outside the repo are read or written at runtime (mangonel-config.json's /opt/llm paths are
inert data - the copy the plan ordered - and nothing in the tree references the file, I grepped); no secrets in
the diff (grepped the new JSON for keys/tokens/passwords/private blocks). Commits: one per step, named-path adds
only (6a54e4d650 planner.hpp + the test; 76989e423e the 4 fixtures + the config copy + the test; 9ef95b3b18 and
6a4f4f7c4b the two reports, force-added past the shared info/exclude's REPORT-*.md, the house way), no
Co-Authored-By/Claude-Session/Assisted-by lines (grepped the bodies).

### Low (carried from the prior review, unchanged - neither is a plan item of this run)

- L1 - a degenerate `ram 0` fixture with two or more `node` lines still reaches mul_div's saturation
  (src/mem/planner.hpp:174; node_total falls back to ram_bytes at :286-290; parse() refuses only node_sum > ram,
  :536-541) - the node capacity prints ~0ull, the verdict stays invalid via the pinned-total check. Unfixed, as
  the prior review left it; not this plan's scope.
- L2 - the core's products are unbounded on absurd fixture inputs, and the fix makes the K/V product three
  factors: `kv_slots * kv_cells * kv_bytes_per_token` (src/mem/planner.hpp:235), plus the pair product at :419
  and the printed pair at :602. Fixture/CLI input only; P2a's settings validation (ARCH 4) still does not exist
  to bound it. Same exposure as before, one factor wider.

### Nits

- N1 - REPORT-p2-planner-production.md:178-180, the Mac's "trained 262144 shape" aside, counts the pre-fix way:
  "need 11.95 GiB (K/V 2 x 262144 x 15636 = 7.63 + weights 1.31 + the 3.00 reserve), leaving 13.05 GiB". Under
  the fixture's own reservation shape (kv_slot_slack 1, kv_cell_slack 128: 3 x 262272 x 15636 = 11.46 GiB) need
  is 15.77 GiB and the arena 9.23 GiB. The sentence's point - 262144 is valid at these figures - holds either
  way (15.77 < 25.00 GiB), and it is a prose aside, not a pinned figure or a code path; but it contradicts the
  fix the same report establishes, and should say the fixture-shape numbers if it stays.
- N2 - REPORT-p2-planner-production.md:262, section 8 item 4's "(0.06 GiB at 512K)" does not match the product
  it spells: 128 cells x slots x 11616 is 0.0042 GiB at 3 slots and 0.0235 GiB at mangonel's 17. "No verdict
  moves" holds at any of the three figures (each is below every slack the report lists). Report-only.
- N3 - carried: the fixtures' `overhead_device` is 1 byte over the tree's truncating arithmetic - paul.txt:29
  (2237241754), mangonel.txt:51 and mortar.txt:27 (2040109466) are round(1.4 GiB) + 700/512 MiB where
  tools/qfn_fit.py:55-56's figures truncate to 2237241753 / 2040109465. Immaterial to every verdict (the prior
  review's N1); noting it so nobody "discovers" the byte later.

## Plan conformance (every ask of PLAN-p2-planner-report.md, and the refs it binds)

1. **Run the planner (--plan) on the live production configs as they are NOW** (mangonel 4x T4 / 251 GiB RAM;
   mortar 9070 XT 16 GB / 96 GB RAM, --vram-reserve-mib 512 since 12-16; Paul P40 24 GB, 31 GB RAM, 2 x 512K;
   the Mac M2 Max 32 GiB, Metal, 2 x 512K, parallel 2, the note's 3 x 524416 cells = 24.6 GB beside the 26.8 GB
   cap) - DONE, commit 76989e423e: the four fixtures carry the live figures, each cited in its header (mangonel
   parallel 16 from the live config, the 512 MiB reserves, Paul's 31 GiB, the Mac at 2 x 512K with the note's
   shape). I re-ran `mem-plan` on all four (scratch/review-p2-planner-report/*.plan.txt): 0/0/0/1, every output
   byte-identical to the coder's saved scratch/production-*.plan.txt, and every figure of the production
   report's section 4 reproduces from them.
2. **Copy the configs read-only into fixtures** (the manager placed mangonel's; describe the others from the
   plan's numbers) - DONE: tests/fixtures/mem_planner/mangonel-config.json (the verbatim 150-line copy, inert -
   nothing reads it), the other three described from the plan's numbers in their fixture headers.
3. **REPORT-p2-planner-production.md: per config fits / over-allocated (flagged) / cannot run** (the
   ref/DECISIONS-ken-p3.md CHANGE) - DONE, commit 9ef95b3b18, section 4: mangonel/mortar/Paul fit (valid); the
   Mac over-allocated (flagged) - invalid by 2.22 GiB, but the weights + minimum working set (4.31 GiB) sit far
   inside the 25.00 GiB cap, so per the CHANGE it is loaded/warned/flagged, not refused; none cannot-run. The
   verdict vocabulary matches the CHANGE exactly, and the Mac's CTX-8 offer text is ready (473447 at 2 / 1 at the
   full 512K, force_config, cancel), pinned maximal by re-planning in the test.
4. **The numbers per pool** - DONE: section 4 gives every pool in bytes and GiB per config, and the table test
   pins every one of them (I re-derived each: the host capacities incl. max(4 GiB, 10 %), the per-node halves,
   the TTM-bound pinned capacity, the Metal min-of-three, the even splits, the expert tiers).
5. **The planner's figure vs the engine's own load line where known (Paul: 17.02 vs 14.82 GiB)** - DONE,
   section 5: the planner's figure is now 17.02 GiB exactly (3 x 524288 x 11616 - I reproduced it and the
   `gib()` pin), the Mac's note reproduced to the digit (24.60 GB / 26.84 GB), and Paul's 2.20 GiB residual
   recorded as the reserved-vs-backed distinction the guarantee header names (kv_ctx_guarantee.hpp:30-31,
   49-52), with the verbatim-line ask to the manager (section 7 item 5). The plan's own parenthetical - "the
   planner's figure vs the engine's own load line where known (Paul: 17.02 vs 14.82 GiB)" - names 17.02 as the
   planner's figure and 14.82 as the engine's; the fix lands the planner on the plan's figure and the report
   records the pair the plan asked to see. Not a deferred item: the residual is the plan's own pair, explained
   and asked, not a skipped fix.
6. **Fix the planner where it disagrees with the engine, with a test** - DONE, commits 6a54e4d650 + 76989e423e:
   the pool now counts the engine's load-time reservation ((G + kv_slot_slack) slots x (max_context +
   kv_cell_slack) cells x bytes, both keys defaulting to 0), and the test really exercises it - a new unit block
   pins Paul's shape to 17.02 GiB, the Metal rounding to 524416 cells, the window capped at the slot's cells
   past the context (524400 resident < 524416 cells) and the slack-0 default; the parser check pins both new
   keys; the table test pins the reservation shape and every pool figure on all four fixtures. 197 checks OK
   (I ran it; 183 -> 197 = the 14 added CHECK sites, counted).
7. **No GPU** - DONE: the planner is pure arithmetic and every test a CPU-only byte count. I ran nothing
   GPU-bound either: no engine, no CUDA/HIP binary built or run, no nvidia-smi; the engine files were read for
   citations only.

Bound refs, checked item by item:

- ref/PLAN-migration.md P2 item 9 ("The planner report on all four production configs: valid/invalid with
  numbers (rv-Q4)") and the P2 exit ("REPORT-planner-production.md lists each production config valid or
  invalid. Invalid ones go to the manager before P3 ships, with the CTX-8 offer text ready") - DONE as content:
  REPORT-p2-planner-production.md section 4 lists each config's verdict; the one invalid config (the Mac) goes
  to the manager with its CTX-8 offer text ready. The file-name difference (the task plan names it
  REPORT-p2-planner-production.md) is documented in the file's preamble and follows the prior review's N2
  precedent - a manager naming call, not a missing item.
- ref/DECISIONS-ken-p3.md's CHANGE (1.4 does not refuse over-allocated context; it loads, warns, FLAGS; refusal
  only where the weights + minimum working set cannot fit) - the report's verdict vocabulary and the Mac's
  treatment follow it exactly (section 4), and the report records that P2 is observe-only with P3's load landing
  the flag.

Nothing the plan requires is missing or deferred by the coder; no test was changed from "answered" to
"refused/fails" (the Mac fixture was invalid before this diff and is invalid after - the fixture's shape changed
to the plan's live 2 x 512K, not the verdict's direction), and no assertion is weakened (every pre-existing
CHECK either stands unchanged or is re-pinned to a new figure the test also re-plans for maximality; I diffed
every changed CHECK).

## What I verified myself (CPU-only, in this worktree)

- Build: the coder's scratch/build-p2prod is current - `ninja mem_plan mem_planner_test` "no work to do".
- **mem_planner_test: 197 checks OK, rc 0** (direct run) and `ctest -R mem_planner_test` 1/1 - the plan's one
  test module, run one at a time. The report's count matches.
- Baseline reproduced: I extracted the base commit's planner.hpp/plan_main.cpp/test/fixtures into
  scratch/review-p2-planner-report/base/, built both with `g++ -std=c++20 -Wall -Wextra -Werror` (clean) and
  ran the base test from the base root: **183 checks OK** - the report's baseline figure. The base CLI on the
  base fixtures: 0/0/0/1, all four outputs byte-identical to the coder's saved scratch/baseline-*.plan.txt.
- HEAD syntax: `-Wall -Wextra -Werror -fsyntax-only` over the header (through a TU), the CLI and the test:
  clean, as the report claims.
- `mem-plan` on the four live fixtures: mangonel/mortar/Paul exit 0 (valid), the Mac exit 1 (invalid), outputs
  byte-identical to the coder's saved scratch/production-*.plan.txt; `--json` on the Mac parses (json.tool) and
  carries the new kv_slots/kv_cells keys. Every number in REPORT-p2-planner-production.md section 4 reproduces
  from these runs (I re-derived the bytes independently: the products, the splits, the shortfalls, the
  15636 B/cell band and its verdict-invariance, the 262144 aside's 7.63/11.95/13.05 - see nit N1 for the shape
  the aside should have used, the mangonel delta decomposition 12180258816 + 17716740096 = 29896998912, the
  mortar's 188 MiB freed and 11.60 GiB of TTM room, Paul's 15.47/11.53 GiB no-drafter figures, section 8's
  24.87 GiB decimal-31 GB reading).
- Feature OFF unchanged: CMakeLists.txt is not in the diff (the targets sit under MAYA_BUILD_TESTS as before),
  and at the code level the slack-0 default is pinned by the test (r4: 2 slots x 524288 cells, the plain count)
  with all 183 pre-existing checks passing unchanged through the new formula.
- Generated files: serve/qfn_engine.py, engines/ and tools/ - 0 files in the diff (name list checked). The
  generate-from-source rule never engaged.
- Locks/threads/stdout: none introduced; the CLI is untouched.
- No paths outside the repo at runtime, no secrets: the fixtures' tests read only in-tree relative paths
  (tests/mem_planner_test.cpp:68-76); mangonel-config.json is inert data (no code references it - grepped);
  the new JSON carries no keys/tokens/passwords.
- Commits: one per step, named-path adds only, no attribution lines (bodies grepped); the two report commits
  force-added past the shared info/exclude (REPORT-*.md, line 28), the house way.

## GPU tests (left to the manager; none owed to merge this diff)

This diff is pure CPU arithmetic plus fixtures and reports, so nothing here needs a card to merge. The
production report's section 7 lists the six GPU-bound items for the manager, carried from the prior report:
(1) the live configs through `mem-plan --plan` per host (mangonel's config now in-tree; confirm the fixtures'
figures against the live machines - mortar's TTM pages_limit, Paul's live reserve); (2) P2 item 2's
named-overhead measurement (the verdicts are insensitive at the margin: mangonel 11.27 GiB/card, mortar 11.73,
Paul 19.55 of slack; the Mac's 2.22 GiB over-allocation can only widen with measured overheads); (3) P3's
load-time use + the flag and the GM gate's reconcile; (4) R26's G3 on mangonel (2+2 sockets); (5) Paul's engine
load line verbatim (to close the 2.20 GiB reserved-vs-backed residual with the engine's own numbers); (6) the
Mac's/mortar's/Paul's live configs confirmed in their JSONs. I ran none of them and touched no GPU.

## Review process notes

- The brief cites tools/review_lint.py and plans/arch-next/SPEC-saguaro.md; neither exists in this tree (the
  spec lives at ref/SPEC-saguaro.md, untracked), as the prior review found. The "Rules checked" line is written
  above regardless.
- REVIEW-RESULT.md is named by the shared .git/info/exclude (line 42), so the commit uses `git add -f` - the
  same house way the prior review and the report's own commits used.
- Nothing else was edited or committed; my build outputs, the extracted base tree and the probe runs live under
  scratch/review-p2-planner-report/.

(End of REVIEW-RESULT.md)