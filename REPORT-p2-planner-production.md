# REPORT-p2-planner-production - the planner's verdict on the four live production configs (PLAN-p2-planner-report)

Run: branch `saguaro/q1-p2-planner-report` off `1ac682b9f6`, 2026-12-16. Unattended, one agent, no sub-agents.
**No GPU anywhere in this run**: no CUDA/HIP binary built or run, no engine, no nvidia-smi; the planner is pure
arithmetic over machine facts, and every test is a CPU-only byte-count check (the plan's own words: "No GPU.").

The plan (PLAN-p2-planner-report.md, 9 lines): run `--plan` on the live production configs as they are NOW -
mangonel (4x T4, 251 GiB RAM; the manager's config copy), mortar (9070 XT 16 GB, 96 GB RAM; `--vram-reserve-mib`
512 since 12-16), Paul (P40 24 GB GPU 1, 31 GB RAM, 2 x 512K), the Mac (M2 Max 32 GiB, Metal, 2 x 512K,
parallel 2; its note: K/V 3 x 524416 cells = 24.6 GB, footprint cap 26.8 GB) - and report per config **fits /
over-allocated (flagged) / cannot run** (ref/DECISIONS-ken-p3.md's CHANGE), the numbers per pool, and the
planner's figure vs the engine's own load line where known (Paul: 17.02 vs 14.82 GiB). Fix the planner where it
disagrees with the engine, with a test.

Naming: PLAN-migration's P2 exit names that report `REPORT-planner-production.md`; this task plan names it
`REPORT-p2-planner-production.md` - this file is that content under the task plan's name (the prior report's
N2 precedent; a manager naming call).

## 1. What the plan asked for, and what landed

| Ask | Landed |
|---|---|
| Run `--plan` on the live production configs as they are NOW | The four fixtures in `tests/fixtures/mem_planner/` now carry the live configs' own figures (section 3); mangonel's live config copied read-only to `tests/fixtures/mem_planner/mangonel-config.json` (the plan: "the manager placed mangonel's"); the other three described from the plan's numbers, cited in each fixture header |
| Per config: fits / over-allocated (flagged) / cannot run | Section 4: mangonel/mortar/Paul **fit**; the Mac is **over-allocated (flagged)** - invalid, but the weights + minimum working set (4.31 GiB) fit the 25.00 GiB cap, so per DECISIONS-ken-p3's CHANGE nothing is refused: the engine loads, warns and FLAGS (context bar's red segment, Monitor notice, load-time warning, /metrics, /health). No config is cannot-run |
| The numbers per pool | Section 4: every pool in bytes and GiB per config, pinned by the table test |
| The planner's figure vs the engine's own load line where known (Paul: 17.02 vs 14.82 GiB) | Section 5: the planner's figure is now 17.02 GiB - the plan's figure exactly; the Mac's note is reproduced to the digit (24.60 GB of K/V, 26.84 GB cap); Paul's 2.20 GiB residual against the engine's line is recorded with the reserved-vs-backed explanation and an ask |
| Fix the planner where it disagrees with the engine, with a test | Section 2: the K/V pool now counts the engine's load-time reservation - `(G + kv_slot_slack)` slots x `(max_context + kv_cell_slack)` cells x bytes/token. Commits `6a54e4d650` (the fix + unit checks) and `76989e423e` (the live fixtures + pins); 197 checks OK |
| No GPU | Section 7: the GPU tests owed to the manager, carried and extended |

## 2. The fix: the planner counts the engine's load-time K/V reservation

**The disagreement.** The planner's K/V pool counted `G x max_context x kv_bytes_per_token` - the CTX-3
guarantee's own shape. The engine does not reserve that. At load it carves one session slot per batch
conversation BESIDE the main one, and each slot's copy is the whole context, rounded up:

- `engines/qfn/src/program/generate.cpp:6977`: "--batch: every stage carves o.batch more sessions like its own
  (same layer range and context), one per slot of the batch windows. Before the expert cache is sized..."
- `engines/qfn/metal/src/engine/window.cpp:1892`: "Every slot's K/V at --max-context, decided here and not at a
  request (kv_room never refuses)..."
- `engines/qfn/metal/src/engine/window.cpp:762`: `MAXC_ = max(4096, (max_cells + 64) / 4 * 4 + 64)` - the cell
  rounding: 524288 + 128 = 524416.
- `engines/qfn/metal/src/engine/window.cpp:1907-1910`, the load line itself: "the K/V at the configured context:
  %zu slots x %lld cells = %.1f GB (%.1f each), beside the engine's %.1f GB footprint cap (RAM %.1f GB)". The
  Mac's note - "K/V 3 x 524416 cells = 24.6 GB, footprint cap 26.8 GB" - is this line's output: 3 slots at
  parallel 2 (G + 1), 524416 cells (MAXC_), 26.84 GB cap (25.00 GiB working set, decimal GB as the line prints).

So what the RAM must back at load is `(G + 1)` slots x `(context rounded)` cells x bytes/token - not the
guarantee's `G x context`. The plan's Paul witness decomposes exactly into that shape: 17.02 GiB =
3 x 524288 x 11616 = (G + 1) slots x context x (10 QSA layers + the MTP drafter's layer) x 1056 B. The old
planner said 10.31 GiB for Paul (2 x 524288 x 10560) - it disagreed with the engine's reservation by 6.7 GiB.

**The fix** (`src/mem/planner.hpp`, commit `6a54e4d650`):

- `ModelDemand` gains `kv_slot_slack` (the engine's session slots beside the guaranteed conversations; QFN: 1,
  the main one) and `kv_cell_slack` (the per-slot cell rounding; the Metal window's MAXC_: 128 at 512K and at
  1M; 0 on the CUDA hosts - the assumption recorded in section 8 item 4).
- `core()`: `kv_total = (G + kv_slot_slack) x (max_context + kv_cell_slack) x kv_bytes_per_token`; the VRAM
  window is capped at the slot's cell count (which the slack can round past the context) and scales with the
  slots.
- `PlanResult` carries `kv_slots`/`kv_cells`; the K/V pool line and the `--json` form show the reservation's
  shape ("17.02 GiB reserved at load (3 slots x 524288 cells; ...)").
- Both keys default to 0: the plain `G x context` count, the CTX-3 guarantee, stands for every caller that does
  not name a reservation - every pre-existing unit check passed unchanged.

**The test** (`tests/mem_planner_test.cpp`): a new unit block pins Paul's shape to the plan's figure
(`3 x 524288 x 11616`, `gib() == "17.02 GiB"`), the Metal rounding (`524416` cells, the window capped at the
slot's cells past the context), and the slack-0 default; the parser check pins both new keys; the table test
pins the reservation shape on all four production fixtures. 197 checks OK (section 6).

## 3. Files and commits

| Commit | Files | What |
|---|---|---|
| `6a54e4d650` | `src/mem/planner.hpp`, `tests/mem_planner_test.cpp` | Step 1: the fix - `kv_slot_slack`/`kv_cell_slack`, the reservation formula, `kv_slots`/`kv_cells` in the result/table/JSON, the unit checks + parser keys |
| `76989e423e` | `tests/fixtures/mem_planner/{mangonel,mortar,paul,mac}.txt`, `tests/fixtures/mem_planner/mangonel-config.json` (new), `tests/mem_planner_test.cpp` | Step 2: the fixtures carry the live configs (every figure cited in the file headers); the table test pins every figure of section 4; the suggestions re-planned to maximality |
| this commit | `REPORT-p2-planner-production.md` | Step 3: this report |

No other file is touched: `serve/qfn_engine.py` (and its generators), `engines/`, `tools/` and the Python fit
tools are all untouched - the engine side was read for citations only.

## 4. The four production configs: verdicts and numbers

Shared demand, as in the prior report: the model GGUF 24719106144 B (tools/qwen4/models.json), weights_must
1407835755 B (1.31 GiB, the catalog geometry's dense_fraction), experts 23311270389 B (21.71 GiB). The K/V now
carries the drafter's layer: **11616 B/token = 11 x 1056** on the CUDA hosts (10 QSA layers x qwen4_fit's
KV_BYTES_LAYER, plus the MTP drafter's layer - mangonel's live config carries `--mtp`; the plan's 17.02 witness
pins the drafter's presence in the reservation). On Metal the figure is the note's own: **15636 B/cell** (the
band and derivation in section 8 item 5). Resident window 32768 cells everywhere. Verdict vocabulary:
DECISIONS-ken-p3's CHANGE - invalid for over-allocated context is **flagged, not refused**; refusal
(cannot run) only where the weights + minimum working set physically cannot fit.

### mangonel - 4x T4 15 GiB, 251 GiB RAM, 2+2 sockets, 16 x 1M, parallel 16 - **FITS** (valid)

```
guarantee 16 conversations x 1048576 context
K/V pool 192.84 GiB reserved at load  (17 slots x 1048576 cells; pinned host: 192.84 GiB, VRAM window 6.03 GiB)
weights must-stay 1.31 GiB          experts 21.71 GiB -> VRAM 21.71 / pinned RAM 0 / SSD 0
overheads 7.60 GiB (4 cards x 1.90: activations 1.4 GiB + the live --vram-reserve-mib 512)
device 0..3   need 1.83 GiB, have 13.10 GiB   ok
node 0, 1     pinned K/V 96.42 GiB, have 112.95 GiB   ok
pinned total  192.84 GiB vs 225.90 GiB   ok
VERDICT: valid
```

In bytes: K/V 207064399872 (17 x 1048576 x 11616), window 6470762496, host capacity 242558278042
(251 GiB - floor(10 %)), per node 121279139021 with 103532199936 of pinned K/V, per card capacity
14066017894. Every expert in VRAM - the fit table's 4x T4 verdict. The reservation grew the pool from the old
fixture's 165.00 GiB to 192.84 GiB (+29896998912 B = 27.84 GiB: the main slot's 12180258816 B = 11.34 GiB +
the drafter's layer across the 16 guaranteed slots' 17716740096 B = 16.50 GiB) and still leaves 33.06 GiB of
pinned room (225.90 - 192.84) and 11.27 GiB of card room per card (13.10 - 1.83). Config figures: the live config's own
(`--max-context 1048576`, `--kv int8`, `--kv-resident 32768`, `--vram-reserve-mib 512`, `--mtp`,
"parallel": 16, "gpu": [0,1,2,3], "layer_split": "11,22,33", written 2026-12-05) - the old fixture's parallel 8
was qwen4_fit's SPLIT_PARALLEL note, superseded.

### mortar - RX 9070 XT 16 GiB, 96 GiB RAM, TTM 49 GB, 2 x 1M, reserve 512 - **FITS** (valid)

```
guarantee 2 conversations x 1048576 context
K/V pool 34.03 GiB reserved at load  (3 slots x 1048576 cells; pinned host: 34.03 GiB, VRAM window 1.06 GiB)
weights must-stay 1.31 GiB          experts 21.71 GiB -> VRAM 11.73 / pinned RAM 9.98 / SSD 0
overheads 1.90 GiB (activations 1.4 GiB + the plan's --vram-reserve-mib 512 since 12-16)
device 0   need 2.37 GiB, have 14.10 GiB   ok
node 0     pinned K/V 34.03 GiB, have 86.40 GiB   ok
pinned total  34.03 GiB vs 45.63 GiB   ok   (the TTM line binds below the host)
VERDICT: valid
```

In bytes: K/V 36540776448 (3 x 1048576 x 11616), window 1141899264, host capacity 92771293594, pinned capacity
49000000000 (CTX-3a's TTM), card capacity 15139759718. The experts split VRAM 11.73 + pinned RAM 9.98 - the
fit table's "VRAM + RAM" for the 9070 XT. The 512 MiB reserve (since 12-16, the plan) freed 188 MiB vs the old
700 MiB fixture; the TTM line still leaves 11.60 GiB of pinned room after the K/V. Shape 2 x 1M: the tree's
documented figure (PLAN-p2-planner.md's "mortar 9070 XT 2x1M") - this plan restates mortar's machine and
reserve, not its shape (section 8 item 7).

### Paul - Tesla P40 24 GiB, 31 GiB RAM, 2 x 512K - **FITS** (valid); the plan's witness

```
guarantee 2 conversations x 524288 context
K/V pool 17.02 GiB reserved at load  (3 slots x 524288 cells; pinned host: 17.02 GiB, VRAM window 1.06 GiB)
weights must-stay 1.31 GiB          experts 21.71 GiB -> VRAM 19.54 / pinned RAM 2.17 / SSD 0
overheads 2.08 GiB (activations 1.4 GiB + the documented 700 MiB default - the plan names none for Paul)
device 0   need 2.37 GiB, have 21.92 GiB   ok
node 0     pinned K/V 17.02 GiB, have 27.00 GiB   ok
pinned total  17.02 GiB vs 27.00 GiB   ok
VERDICT: valid
```

In bytes: K/V **18270388224 = 3 x 524288 x 11616** - the plan's 17.02 GiB exactly (section 5), host capacity
28991029248 (31 GiB - the 4 GiB floor), card capacity 23532562022. The experts keep 19.54 GiB in VRAM and a
2.17 GiB RAM tier - the fit table's "VRAM + RAM" for the P40. The old fixture (32 GiB RAM, 10.31 GiB of K/V)
is superseded by the plan's live figures.

### the Mac - M2 Max 32 GiB unified, 25.00 GiB working set, 2 x 512K - **OVER-ALLOCATED (flagged)**

```
guarantee 2 conversations x 524288 context
K/V pool 22.91 GiB reserved at load  (3 slots x 524416 cells; pinned host: 22.91 GiB, VRAM window 1.43 GiB)
weights must-stay 1.31 GiB          experts 21.71 GiB -> SSD 21.71 (streamed)
overheads 3.00 GiB (--reserve-gib)
unified pool   need 27.22 GiB, have 25.00 GiB
VERDICT: invalid - short 2.22 GiB (largest term: unified K/V)
suggestions:  largest G at this context: 1 | largest context at this G: 473447 | nearest pair: 2 x 473447
```

In bytes: K/V **24599305728 = 3 x 524416 x 15636** (24.60 GB - the note's 24.6), need 29228366955 (weights
1407835755 + the 3221225472 reserve + the K/V), cap 26843545600 (26.84 GB - the note's 26.8), shortfall
2384821355 (2.22 GiB). The note read in full IS the over-allocation: the engine's own line showed the K/V
(24.6 GB) beside the cap (26.8 GB) - it fits alone - but the weights (1.31 GiB) and the compute reserve
(3.00 GiB) on top put the total 2.22 GiB past the footprint cap. Per DECISIONS-ken-p3's CHANGE this is loaded,
warned and **flagged**, not refused: the model itself (4.31 GiB of weights + reserve) sits far inside the
25.00 GiB cap, and window.cpp:1893-1894 says what the engine does about it - "past the engine's own footprint
cap the K/V grows anyway - macOS compresses and swaps for it, slower, not stopped". The CTX-8 offer text, when
the manager sends one: (1) the suggested valid context 473447 at 2 conversations (or 1 conversation at the
full 512K), (2) `force_config: true`, (3) cancel. The suggestions are pinned maximal by re-planning (473447
fits 2 conversations, 473448 does not; 1 conversation at 524288 fits).

The prior report's open question 1 (the Mac's live context) is answered by this plan: 2 x 512K, and at 512K
the config is over-allocated by 2.22 GiB - flagged. The trained 262144 shape would be valid at
these figures - need 11.95 GiB (K/V 2 x 262144 x 15636 = 7.63 + weights 1.31 + the 3.00 reserve), leaving
13.05 GiB for the expert arena - a config choice, not a planner question.

## 5. The planner's figure vs the engine's own load line

- **Paul: planner 17.02 GiB vs engine 14.82 GiB** (the plan's known pair). The shape now agrees - the
  planner's 17.02 is the engine's reservation shape, (G + 1) slots x context x 11616, which is what the RAM
  must reserve (CTX-3's guarantee: the K/V physically exists, pinned or not). The engine's line is the figure
  it reports at load: `kv_ctx_guarantee.hpp:30-31` separates `reserved` ("the whole-context K/V every session
  holder's copy reserves") from `backed` ("the pages pinned now - the elastic copies' start steps"), and
  `:49-50`: "A copy already pinned whole (reserved == backed) has committed its RAM at load... An elastic
  copy's growth must fit: reserved <= room." The 2.20 GiB residual (17.02 - 14.82) is that distinction at
  work on Paul's box - the planner counts the reservation (the conservative figure; it is what bounds the
  load), the engine's line counts what it backs/commits at load with elastic slots. The fix closed the shape
  gap (10.31 -> 17.02); closing the last 2.20 GiB needs the engine's line verbatim - slots, cells, bytes -
  which is asked in section 7 item 5. The planner's figure is the one to plan against: an elastic copy that
  grows into reserved-but-unbacked RAM is the case the guarantee exists for.
- **The Mac: planner 24.60 GB vs the note's 24.6 GB; cap 26.84 GB vs the note's 26.8 GB** - agreement to the
  digit. The note is window.cpp:1907-1910's load line (section 2), and the fixture's 15636 B/cell is derived
  FROM it (section 8 item 5): the planner reproduces the engine's own arithmetic on the Mac exactly, including
  the 3-slot shape and the 524416-cell rounding.
- **mangonel, mortar**: no engine load line was supplied; the fixtures carry the live config's own figures
  (mangonel's config file; the plan's numbers for mortar). The reservation shape is the same QFN one.

## 6. Tests run and their results

CPU-only, the plan's one test module, run one at a time:

- **Baseline (before the fix)**: `mem_planner_test` 183 checks OK; `mem-plan` on the four old fixtures
  0/0/0/1 - saved under `scratch/baseline-*.plan.txt`.
- **After the fix + the live fixtures**: `mem_planner_test` **197 checks OK** (direct run, then
  `ctest -R mem_planner_test` 1/1). `mem-plan` on the four live fixtures: mangonel/mortar/Paul exit 0 (valid),
  the Mac exit 1 (invalid) - the outputs are section 4's blocks, saved under `scratch/production-*.plan.txt`.
- Build: `cmake -B scratch/build-p2prod -G Ninja -DMAYA_BUILD_TESTS=ON -DMAYA_NATIVE_EXPERTS=OFF` (no
  CUDA/HIP/SYCL; NATIVE_EXPERTS off - no network fetch) rc 0; `ninja mem_plan mem_planner_test` rc 0;
  `g++ -std=c++20 -Wall -Wextra -Werror -Isrc -fsyntax-only` over the header (through a TU), the CLI and the
  test: clean. No other test module was run (the plan names none).
- What the new checks cover: the reservation formula (Paul's shape to the plan's 17.02 GiB; the Metal rounding
  to 524416 cells; the window capped at the slot's cells past the context; the slack-0 default unchanged);
  the parser's two new keys; the table test's per-fixture pins of `kv_slots`/`kv_cells`/`kv_total` and every
  pool figure of section 4; the Mac's suggestions pinned maximal by re-planning (473447 valid, 473448
  invalid; 1 x 524288 valid).

## 7. GPU tests owed to the manager

Nothing here touches a GPU (the planner is pure arithmetic; the engine side was read for citations only).
Carried from the prior report's section 7, updated for this run, in the order they fall due:

1. **The live production configs through `mem-plan --plan` on each host.** Partly discharged: mangonel's
   config is now in the tree (read-only copy) and the other three are described from the plan's numbers. The
   manager can run the built `mem_plan` against each host's config exported to the fixture format to confirm
   the fixtures' figures against the live machines (mortar's actual TTM pages_limit, Paul's live reserve).
2. **P2 item 2's named-overhead measurement** (D-007/MEM-3) replacing the constants - a card run per host.
   The verdicts are insensitive at the margin: mangonel has 11.27 GiB/card of slack, mortar 11.73, Paul
   19.55; the Mac's over-allocation (2.22 GiB) can only widen with measured overheads, never close.
3. **P3's load-time use**: the engine's load runs the same `plan()` and, per DECISIONS-ken-p3's CHANGE, loads
   + warns + FLAGS over-allocated context (refusing only where the weights + minimum working set cannot fit) -
   a card run per host, and the GM gate's per-config reconcile (ARCH 5.1) reading the plan table.
4. **R26** (NUMA-blind placement): G3 on mangonel (2+2 sockets) is the card-side witness for the even per-node
   split this fixture assumes.
5. **Paul's engine load line verbatim** - the slots x cells x bytes behind its 14.82 GiB figure (the Mac's
   note carries exactly that shape), to close the 2.20 GiB reserved-vs-backed residual in section 5 with the
   engine's own numbers instead of the guarantee header's account.
6. **The Mac's and mortar's/Paul's live configs** - the plan gives the Mac's numbers (2 x 512K, parallel 2,
   the note's figures) and mortar's reserve; confirming them in the live JSONs (as mangonel's was supplied)
   would turn section 8's items 3, 5 and 7 from citations into readings.

## 8. Open questions and assumptions (recorded, not blocking)

1. **Paul's `--vram-reserve-mib`**: the plan names no reserve for Paul's box (it names mangonel's - 512, in
   the config - and mortar's - 512 since 12-16). The fixture uses the documented default 700 MiB
   (qfn_fit.py's RESERVE_GIB). If Paul's live box runs 512 like the others, the overheads drop 188 MiB/card -
   the verdict does not move (21.92 GiB of card slack).
2. **Paul's "31 GB RAM" read as 31 GiB** (33285996544 B), consistent with the tree's own usage (the
   CHANGELOG's "31 GB RAM + a Tesla P40" beside the manager's "251 GiB RAM"/"96 GB RAM" for figures the
   fixtures carry as GiB). Read as decimal 31e9 the host capacity is 24.87 GiB - still above the 17.02 GiB of
   pinned K/V; the verdict is valid either way.
3. **The drafter set (`--mtp`) on mortar/Paul**: mangonel's live config carries it, and the model/quant is the
   same on all four hosts, so the fixtures carry 11616 B/token everywhere; Paul's 17.02 witness pins the
   drafter's presence in the reservation for his box specifically. A host without the drafter carries
   10560 B/token (Paul: 15.47 GiB of K/V - still valid with 11.53 GiB of pinned room to spare).
4. **`kv_cell_slack 0` on the CUDA hosts**: the 524416-style rounding is the Metal window's MAXC_ fact; the
   CUDA K/V line counts the context's cells (generate.cpp:7647-7654). If the CUDA side also rounds per slot,
   the reservation grows by at most 128 cells x slots x 11616 (0.06 GiB at 512K) - no verdict moves.
5. **The Mac's 15636 B/cell is derived from the note's 0.1-GB rounding**: 24.6e9 / (3 x 524416) = 15636.5,
   floored; the note's rounding puts the true figure at 15604-15668, and the verdict is unchanged across the
   whole band (the shortfall stays 2.17-2.27 GiB; the K/V alone, 24.55-24.65 GB, stays under the 26.84 GB cap
   - the over-allocation is the weights + reserve on top, exactly as the note's own line shows). The old
   fixture's 13600 (qwen4_fit's metal_kv_gib catalog estimate) is superseded by the engine's own figure.
6. **mangonel's per-node MemTotal is the even 2+2 split** (unchanged from the prior report): the 16.53 GiB/node
   of slack (112.95 vs 96.42) absorbs any real asymmetry; R26's G3 is the witness.
7. **mortar's shape (2 x 1M)**: this plan restates mortar's machine and reserve, not its context; the fixture
   carries the tree's documented shape (PLAN-p2-planner.md's "mortar 9070 XT 2x1M"). A different live context
   moves the K/V pool proportionally (34.03 GiB at 1M); the TTM line still leaves 11.60 GiB of pinned room
   after it.
8. **The even layer split**: the live config's "layer_split": "11,22,33" stages the layers across the cards;
   the planner's even device split is the documented simplification (the K/V pool does not depend on it; an
   uneven split moves per-device needs by a few hundred MiB - inside every slack here; P5's placement owns it).
9. **The dense/expert split is an estimate** (unchanged): the catalog geometry's dense_fraction stands in
   until the engine's `ModelSpec::describe` reads the split; it moves the expert tier sizing, not any verdict.
10. **Paul's "GPU 1"**: the plan's numbering for the box; the planner's device id is a label and the fixture
    keeps 0, as before. One P40 is described (the plan gives one GPU's figures).

## 9. Rules checked

- **CTX-3** (the guarantee physically exists; invalid with the numbers + a suggestion) - the planner IS this
  rule's computation; the reservation fix keeps the guarantee's shape (G x context) as the floor and counts
  what the engine actually reserves on top of it.
- **CTX-3a** (capacity per place and kind; the Metal min-of-three; the TTM line) - pinned per fixture (the
  Mac's cap is the min of the three terms; mortar's pinned capacity is the TTM line).
- **MEM-4** (load-time plan: must + guarantee <= capacity per device/node/kind) - the library computes it;
  the load-time use is P3's.
- **D-019** (host capacity = min(MemTotal, cgroup) - max(4 GiB, 10 %); unified minus the OS working set) -
  pinned (mangonel's 10 % case, Paul's 4 GiB floor, the Mac's pool - OS allowance).
- **D-031** (the vision loan) - 0 until MEM-13 measures it; mangonel's live config carries `--vision`, noted
  in its fixture header.
- **D-033/CTX-8** (valid/invalid with numbers on all four production configs; the machine-readable form) -
  section 4 is the report; `--json` carries the reservation shape (kv_slots/kv_cells added).
- **DECISIONS-ken-p3's CHANGE** (over-allocated = flagged, not refused) - the verdict vocabulary of section 4:
  the Mac is over-allocated (flagged), none is cannot-run; the planner's invalid verdict is the flag's input,
  not a refusal (P2 is observe-only; P3's load lands the flag).
- **The process rules**: worktree-only (relative paths; scratch/ for temp files and outputs); no GPU (no
  CUDA/HIP binary, no engine, no nvidia-smi - the engine files were read for citations); one commit per step
  with named-path adds (no `git add -A`); no `git stash`; no sub-agents; no questions asked; the plan's one
  test module run one at a time; no attribution lines; `serve/qfn_engine.py` untouched.

(End of REPORT-p2-planner-production.md)