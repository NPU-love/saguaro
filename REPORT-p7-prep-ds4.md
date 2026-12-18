# REPORT-p7-prep-ds4 - 1.4 P7 prep: the DS4 + ERNIE port onto the runtime, as a concrete unit plan (design only)

Base: `saguaro/q1-p7-prep-ds4` at `0befbe9e0d` (the int-p5b review commit; the tree carries the P5 integration
`b70a4af776` and the P6a wave `638d0956e5`). Run: unattended, design only - **no code changes, nothing built, no
GPU, no engine, no `nvidia-smi`**, no path outside the worktree, relative paths only, no `cd`, no sub-agents, no
questions asked. The brief's plan (`PLAN-p7-prep-ds4.md`) is design-only and names no test module, so no test was
run (see "Tests").

## What I read

- The brief: `PLAN-p7-prep-ds4.md` (all 12 lines - the four items, the "no code changes" rule, the report's content).
- `ref/ARCH-saguaro.md`: sections 1, 3 (the Model interface; `models/ds4/ernie/` as a second family at :324-326),
  5 (memory: ledger/planner/loans/HostArena), 6 (exec::Plan, ExpertHome :695, the per-engine G3 rule :719-720),
  10 (persistence; conv::Store replaces seven saves and four `SAGUARO_*_SLOT_DIR` names, citing `ds4_main.cpp:1647`,
  :841), 11, 17 (the engine table; the DS4 + ERNIE row :1097), 17.1, 18 (the DS4 mapping rows and the port gate
  block :1145-1149), 21 (the pending measured inputs :1219-1226).
- `ref/PLAN-migration.md`: the P7 row (:277 - "DS4 + ERNIE | L x3 | 24-35 | ARCH 18 mapping; G2 + G3 at the DS4
  1214 + xs2 row + GM + decode during a 32K read"), the per-engine exit list (:284-290), the P3 item list (claims,
  Broker, Evictables, conv-owned state + binding, pre-grow + HostArena, modes, loans, the solo-session deletion),
  the P6 item list (kernel registry :253, names.csv :256, arch rows, Turbo), the gate definitions, the rules.
- `ref/SPEC-saguaro.md`: MEM-1/3/5-9/11-13, CTX-1/3/4/7/8, SCHED-1/2/6/7/9/11/12, PERS-1..5, DRAFT-1..3,
  LIFE-4/5/8/15/16/I4/I5, OBS-2/3, CFG-1..5, PERF-3 (the table :228-236) /7/8, DET-1/6, VER-4/5/6.
- `ref/DECISIONS.md`: the entries the design cites - D-001 (claims, answer_reserve 32K), D-007, D-016, D-025
  (pointer-table A/B), D-027 (one compiled recent_s), D-031 (vision loan), D-034 (Turbo), D-036 - each verified
  present in the file.
- `src/ds4` as it is today: `ds4_main.cpp` (6,015 lines), `ds4_model.cu` (29,816), `ds4_elastic.hpp` (833),
  `ds4_elastic_group.hpp`, `ds4_slots.hpp` (162), `ds4_store.hpp`, `ds4_ep.hpp`, `ds4_borrow.hpp`,
  `ds4_reader_pin.hpp`, `ds4_read_group.hpp`, `ds4_prefetch_recent.hpp`, `ds4_draft_placement.hpp`,
  `ds4_take_fmt.hpp`, `ds4_markov_q8.hpp`, `ds4_vision.cu`, `ds4_packinfo.cpp`, `ds4_ernie_rx.{h,cu}`,
  `ds4_kernels.cu` (the ERNIE section :6313-6844).
- `tools/ds4/build_ernie_rx.sh`, `tools/ds4/pack_ernie55.py`, `tools/ds4/ref_ernie55.py`.
- `docs/ERNIE55.md` (all sections - the pack, the AMD-card-beside-NVIDIA option, the engine's handling, the
  context/cache/RoPE section, section 5's parity check against `ref_ernie55.py`, section 6's measured numbers),
  `docs/SETTINGS.md` (:1142 - the xs2 2-bit drafter, 4.3 GB).
- `tuning/ds4.toml` (631 lines: the header :1-21, the policy rows :26-30), `config/settings.toml`,
  `config/env_reads_allow.txt`, `serve/env_switches.py`.
- The runtime + serve landings in this tree: `runtime/mem/` (ledger, planner, binding + self-test, reconcile, load
  overheads, platform use), `runtime/wire/` (the schema-generated codec, handshake), `serve/engine_client.py`,
  `serve/legacy_driver.py`, `tools/gen_tuning_table.py`, `tools/tuning_schema.py`, `tools/release_gate.py` (the GM
  step), `CMakeLists.txt` (the `saguaro-ds4` output names :1012/:1016, the HIP VMM probe :1059-1099).
- `spec.lock` (the pending lines; CTX-4 at :16 and DET-1 at :74 are `pending: P7`).
- The `SAGUARO_DS4_*` inventory, built from every read shape (the full-prefix and direct `saguaro_env("DS4_...")`
  literals, the wrappers - `env`/`cs_env`/`store_env`/`q8_env`/`envi`/`el_env_mb`/the `env_f`-family - and the
  three dynamic sites) plus the kernel libraries the engine links and the serve stack:
  `scratch/ds4_switches_all.txt` - 417 names (416 runtime-read: 410 engine-source + 3 kernel-library + 3 serve;
  plus HIP_VMM, a configure-time definition); the engine's reads extracted by `scratch/extract_engine_reads.py`;
  classified by `scratch/classify.py`; the coverage pinned two-directionally by `scratch/coverage.py`.

## What changed

One new file, `DESIGN-p7-ds4.md` (384 lines), committed in nine steps. It turns the P7 row into a concrete
unit plan with the brief's four items:

1. **Section 1** - 21 runtime-relevant DS4 pieces mapped to their 1.4 owners (ledger, claims, planner, conv-owned
   K/V, exec plan, Residency, loans, ReadPipeline, conv::Store, wire 3, HostArena, vision loan, Turbo registry),
   each with this tree's `file:line` and the mechanism that replaces it.
2. **Section 2** - the units in dependency order: 4 DS4 (U1 ledger+planner+NUMA staging, U2 conv K/V+claims+
   give-way order, U3 expert tails onto Residency+loans, U4 reader+drafter+store+wire) and 2 ERNIE (E1 the
   `models/ds4/ernie/` family split, E2 the ERNIE_RX helper GPU onto the plan), each release-sized with its gate
   (GS/G2/G3 at the DS4 1214 + xs2 row, GM, decode during a 32K read, G4 where behaviour moves) and its deletion
   list; the entry conditions name the P-phase items the units depend on.
3. **Section 3** - all 417 inventory names classified: 3a's 127 individually (each a tuning row / a capability /
   deleted, with the replacing mechanism) and 3b's 290 in 14 families; 127 + 290 = 417 (= the 416 runtime-read
   names + HIP_VMM, whose verdict lives in the comm family), pinned two-directionally by `scratch/coverage.py`.
   This seeds P6 item 5's `names.csv`.
4. **Section 4** - 15 risks where DS4's speed depends on a runtime piece that does not exist yet, each naming the
   P-phase item that covers it.

Plus section 5's open questions, and a preamble fixing the tree's state (what landed, what did not, the gate rows,
the unit-count calibration).

### Commits (newest first)

| Commit | What |
|---|---|
| `d7f1432121` | the review's N7/N8 citation fixes: ARCH 3:305 (`Model::drafter()`), the solo loop's real span ds4_main.cpp:2391-2589 (both cites), the binding glob runtime/mem/include/saguaro/mem/, ARCH 8:781's real quote, and piece 1's allocation count split into the verified 48 raw + 184 wrapper call lines |
| `74eaf8d154` | the review's B1 + N1-N5: the inventory completed to 416 runtime-read names (every read shape - the 20 wrapper-missed names, plus HELPER_RECENT_NEED/_WIN/_FILLS, which the review's own extraction also missed, read in the helper Knob loop); HIP_VMM reclassified as a configure-time definition (417 in the inventory); 3a 127 + 3b 290 (the stale 268 header corrected); the tree-wide tally redone (432 = 414 + 18); the pin made two-directional |
| `5448f554f1` | the HIP VMM probe citation widened to the block's real span (CMakeLists.txt:1059-1099) |
| `f99e2e86bf` | the switch inventory completed: the runtime reads 394 names, not 389 (3 kernel-library + 2 serve-stack reads added; the '~44 tools/docs' figure corrected to the tree-wide accounting: 14 setup/docs/test names + 2 parse artifacts) |
| `5bc7852c17` | R14's coverage cell cites what the tree says (ARCH 21:1219-1226's pending measured inputs; SPEC:231's "being measured" note) |
| `e28b5d3be7` | Q1's hour total corrected to the units' own estimates (~36.5-47 h vs the row's 24-35 h) |
| `e0e620224a` | the ERNIE gate-row correction: ERNIE has no PERF-3 row (SPEC carries two DS4 rows, :231/:233); ERNIE's references are ERNIE55.md sections 5-6 |
| `7893f5f166` | the tuning-table citations (:10-12) and the resolver's phase owner (P6 items 3/5/6; the P6a wave's p6-tuning-tomls), and the EOF newline |
| `8715bf2849` | the design itself |

Each commit is a named-path `git add` of `DESIGN-p7-ds4.md` (never `git add -A`); no `Co-Authored-By`,
`Claude-Session` or `Assisted-by` lines.

## Files

- `DESIGN-p7-ds4.md` - new, the deliverable (committed; nine commits).
- `REPORT-p7-prep-ds4.md` - this file (committed; see "Deviation" below).
- `FIX-REPORT.md` - new in this round (committed right after this report's update): the finding-by-finding
  mapping of REVIEW-RESULT.md's B1/N1-N10 to what changed; committed with `git add -f` (the shared exclude
  names it, as it names this report - house precedent).
- `scratch/ds4_switches_all.txt`, `scratch/extract_engine_reads.py`, `scratch/engine_reads_all.txt`,
  `scratch/classify.py`, `scratch/coverage.py` - working files, untracked (`scratch/` is gitignored,
  `.gitignore:22`); the design cites `coverage.py` as the two-directional pin for the 417-name check.
- No other file touched. No source, no build file, no test, no `ref/` file changed.

## What the design found (the load-bearing points)

- **ERNIE is not a separate engine.** It is an arch inside `src/ds4` (`Geo::ernie`: `ds4_model.cu:507/621`,
  `ds4_kernels.cu:6313-6844`), plus a helper-GPU dlopen library (`ds4_ernie_rx.{h,cu}`, built with the helper's
  own runtime - `tools/ds4/build_ernie_rx.sh`). ARCH 3:324-326 wants `models/ds4/ernie/` as a second family
  sharing DS4's layers (A9 2.15) - that is unit E1. And **ERNIE has no PERF-3 row in SPEC**: the table carries two
  DS4 rows (mangonel 4xT4 + xs2 drafter at :231 - the row the P7 row names; mortar RX 9070 XT at :233 - 17.3 solo /
  444 8K / 746 at 35.2K, drafting off); grep finds no ERNIE mention in SPEC at all. ERNIE rides the ds4 engine, so
  the P7 row's single gate set covers it; its references are ERNIE55.md section 5's parity check (`ref_ernie55.py`:
  layer 0 to 1e-4 relative, median logits KL 0.008-0.012, every path answers the code-word prompt at 16K and 128K)
  and section 6's field numbers (RTX 5070 + RX 6700 helper: decode 17.3-21.5; the user-reported 2xP40 box: decode
  11.5, a 94K read at 56.7 tok/s).
- **The runtime state at this base.** Landed: `runtime/mem` (ledger/planner/binding/reconcile), `runtime/wire`,
  the P5 serve landings (engine_client, legacy_driver, ranks), the P6a wave (the seven tuning TOMLs via
  p6-tuning-tomls `72643e3f93`, settings, the calibrate driver; p6-names-classify deliberately NOT merged - "its
  deletions wait for Ken", REPORT-int-p6a `638d0956e5`). Not landed: claims/Broker/conv-KV/loans/Evictables (P3),
  the sched//conv//spec//sample unit split (P4), the kernel registry + names.csv + arch rows + Turbo (P6 items
  3/5/6/8), one sampler (P8), artifact::Source (P8), exec::Plan/Comm (P9). `spec.lock`: CTX-4 (1M per engine) and
  DET-1 (exact math) are `pending: P7` (`spec.lock:16,74`) - this port owes them.
- **The switch inventory is large: the runtime reads 416 distinct `SAGUARO_DS4_*` names** - 410 from the engine's
  own sources (every read shape: the full-prefix and direct literals, the wrappers, and the three dynamic sites),
  3 through the kernel libraries the engine links (EXL3_MV1/EXL3_NT in `src/kernels/cuda/exl3.cu`, IQ1M_PDEP in
  `src/kernels/cpu/iq_avx2.cpp`), and 3 through the serve stack (KEEP_THINKING, RESTORE_TURNS, RESTORE_TAIL).
  Plus `SAGUARO_DS4_HIP_VMM`, a configure-time compile definition (CMakeLists.txt:1094, consumed via `#elif
  defined` at ds4_elastic.hpp:343) - 417 in the inventory. The tree carries 432 distinct full-prefix strings
  (`git grep -ohE 'SAGUARO_DS4_[A-Z0-9_]+'`, tracked files): 414 of the inventory's 417 + 18 outside (11
  setup/docs/test names, EXL3_NT2 docs-only, 6 parse artifacts). The classification: 127 individual verdicts (3a)
  + 290 in 14 families (3b), pinned two-directionally by `scratch/coverage.py` (rc 0: every engine read in the
  inventory, every inventory name exactly one verdict). The behaviour-changing deletions -
  ELASTIC_*, BORROW, LEND_SHADOW, FAT_*, SLOT_*, READER*, the Yoco/rewind family, ~37 debug names - are the rows
  Ken reviews per CFG-3 (open question 8 below).
- **tuning/ds4.toml exists and carries the compiled policy rows** (`answer_reserve_cells = 32768` :27 per D-001;
  `recent_s = 120.0` :29 per D-027 - DS4's 120 s elastic hold already folded in), but "Nothing reads these files
  yet - the engines don't" (:10-12). The consumers are P3's claims/Evictables and P6's kernel registry/arch rows/
  names.csv - so the env deletions land per unit as each mechanism moves, not in one sweep.
- **ERNIE_RX has no ARCH 18 row.** The dlopen helper library allocates on a device the main runtime does not
  drive, bypassing MEM-1 entirely. The nearest owner is `exec::Plan`'s ExpertHome (ARCH 6:695 - dev | peer | host
  | file, P9). The design proposes E2 (ledger routing behind the `ernx_api` interface, ARCH 6:719-720's rule:
  switched only where G3 is at least today's) but flags it as open question 2 - it may defer to P9.
- **The unit count exceeds the row.** 4 DS4 units (L, L, L, M-L = 29.5-36 h) + 2 ERNIE units (M, M = 7-11 h)
  = ~36.5-47 h against the migration row's L x3 / 24-35 h. Flagged as open question 1 - a PLAN-UPDATE candidate,
  or absorbed by deferring E2 (the manager's call, not the design's).
- **The gate baselines need a clean re-measure first.** Both DS4 PERF-3 rows are marked "re-measure on a clean
  stamped build" (PERF-8); ARCH 21:1219-1226 lists the stale-build root cause and the clean EP-branch measurement
  (`bench/clean-1215c`) as a pending measured input, and SPEC:231's source note says the clean EP-branch build is
  being measured. The manager owes that re-measure before the port's first A/B (open question 6).

## Units planned (matching the P7 row)

| Engine | Row | Units | Headline dependency |
|---|---|---|---|
| DS4 | DS4 + ERNIE, one shared row (L x3) | U1 ledger + planner + NUMA staging (L, 8-9 h); U2 conv K/V + claims + the give-way order (L, 8-9 h); U3 expert tails onto Residency + loans (L, 8-9 h); U4 reader + drafter + store + wire (M-L, 5.5-9 h) | P3/P4/P6 land first; U1 -> U2 -> U3 -> U4; U2 needs claims + Broker; U4 needs conv::Store (P4), the ReadPipeline and wire 3 |
| ERNIE | same row | E1 the `models/ds4/ernie/` family split (M, 3.5-5.5 h); E2 the ERNIE_RX helper GPU onto the plan (M, 3.5-5.5 h) | E1 after U1 (overlaps U2/U3); E2 after U3 - or deferred to P9 (open question 2) |

Each unit ends at a mergeable, gated state (GS + G2 + G3 at the DS4 1214 + xs2 row + GM + decode during a 32K
read; G4 where behaviour moves), with its deletion list in the design's section 2. The per-engine exit list
(PLAN-migration.md:284-290) applies at the row's end: the parity matrix row no cell worse, the Windows (clang-cl)
build, the raw-allocation allowlist entry removed, the per-model kernel copies on `saguaro_kernel_variants` or
templates, the Windows support level in docs.

## Tests run and their results

**None.** The brief's plan is design-only ("No code changes", `PLAN-p7-prep-ds4.md:12`) and names no test module,
and the run rule is to run only the test modules the plan names. No source changed, so there was nothing to build
or test; no GPU, no engine, no `nvidia-smi` was run. The verification this task could do was reading and pinning:

- Every `file:line` cited in the design was checked against this tree (the elastic/take/borrow/lend-shadow/reader/
  slot/ERNIE_RX entries, the CMake output names, links and HIP VMM probe, the spec.lock lines, the tuning policy
  rows, the ARCH 10:841 and ARCH 18:1145-1149 gate citations, and the five non-engine read sites added with the
  inventory: exl3.cu:2784-2798, iq_avx2.cpp:428, frontend.py:359-362, server.py:1605-1608/11418).
- The switch inventory was built from every read shape (the engine's 410 reads extracted by
  `scratch/extract_engine_reads.py`) plus the engine's linked kernel libraries and the serve stack, and the
  classification pinned two-directionally: `scratch/coverage.py` rc 0 - all 410 engine reads are in the
  inventory, every one of the inventory's 417 names is mentioned in the design, 127 in the 3a table, every 3a
  name an inventory name (no typos), the 3b families disjoint and summing with 3a to 417 exactly
  (127 + 290 = 417).
- The cited decision entries (D-001/007/016/025/027/031/034/036) verified against `ref/DECISIONS.md`; the P3/P6
  item lists verified against `ref/PLAN-migration.md`.
- Six self-caught errors were corrected in the fix-up commits rather than shipped: the tuning-file citation lines
  (:11-13 -> :10-12) and the resolver's phase owner; the ERNIE "row" claim (SPEC has no ERNIE row - the two DS4
  rows at :231/:233 are not ERNIE's); the Q1 hour total; R14's unsourced "round 4" wording; the inventory's
  missing non-engine reads (389 -> 394: the kernel-library and serve-stack sites, found by diffing the tree-wide
  grep against the engine inventory); and the HIP VMM probe citation (CMakeLists.txt:1095-1097 -> the block's
  real span :1059-1099).

## GPU / card tests owed to the manager (listed, not run)

None of these were run here (design only). They are owed to the manager when the port is implemented:

- **The clean stamped build re-measure of both DS4 PERF-3 rows before the port's first A/B** (PERF-8): mangonel
  4xT4 (DS4 1214 + xs2: decode 20.8 / 13.0 / 8.2 per chat at 1/2/4; 8K read 299; 32K read 470 at 35.2K, drafting
  off) and mortar RX 9070 XT (17.3 solo / 444 8K / 746 at 35.2K, drafting off). ERNIE has no row - its references
  are ERNIE55.md section 6's field numbers.
- **Per unit:** GS (stamp/clean); G2 (KL - DS4 is E1 placement-variant, <= 1.5x the base-vs-base floor,
  SPEC:151; ERNIE's parity reference `ref_ernie55.py` - layer 0 to 1e-4, median logits KL 0.008-0.012); G3 (the
  row above, clock-locked, interleaved, 2 loads per arm); **decode during a 32K read** (the row's own gate,
  ARCH 18:1145-1149); GM (VER-4: 200K + max_context + restores + two long + the impossible config + the 1M from
  the per-release saved file - CTX-4 is pending P7); G4 where behaviour moves (save -> restart -> restore, the exit
  budget, a give-way mid-read, the drafter); the lone-chat speed from every origin after U4 deletes the solo loop
  (SCHED-1/2).
- **The quiet-point waits** (`saguaro_quiet_wait_seconds`) measured during a read on cards - the take's ~0.6 s
  worst-case estimate (design R2; ARCH 21 lists it pending P3).
- **The pointer-table A/B** inside U2's G3 on T4 if P2.5 says pointer tables (PERF-7, D-025: > 0.5 % goes to Ken).
- **The 2xP40 ERNIE case** (ERNIE55.md section 6) for E1/E2; Paul P40 idle-only.
- **Windows (clang-cl) builds** + the Windows support level in docs (the per-engine exit list).
- **The ERNIE_RX helper library's CI build** (HIP, as today) if E2 ships.

## Open questions (for the manager / Ken)

1. **Unit count vs the row (Q1).** The design's 4 + 2 units = ~36.5-47 h against the migration row's L x3 /
   24-35 h. PLAN-UPDATE candidate - or absorb by deferring E2 to P9 (question 2). The design flags rather than
   absorbs.
2. **ERNIE_RX ownership (Q2/R12).** No ARCH 18 row covers the helper GPU; its dlopen library bypasses MEM-1. Is
   E2 in P7 (ledger routing behind the `ernx_api` interface) or deferred to P9's ExpertHome? Until then the
   helper's allocations stay off-ledger and are named in the release notes (MEM-1's allowlist entry keeps its phase
   line).
3. **conv::Store timing vs U4 (Q3/R5).** U4 deletes the slot machinery only when the Store exists (P4). If P4
   slips, U4 keeps the slot machinery behind a Store interface - flagged, not absorbed.
4. **recent_s (Q4/R3).** Compiled 120.0 (D-027; `tuning/ds4.toml:29`) but ONE value for all families, set by P0's
   agent-gap p90 measurement (ARCH 21:1220). If the p90 moves, DS4's give-way re-gates with it.
5. **The pointer-table A/B (Q5/R4).** The P2.5 verdict per backend is pending (ARCH 21:1221); if pointer tables,
   the A/B runs inside U2's G3 on T4 (> 0.5 % to Ken, D-025).
6. **The clean-build re-measure (Q6/R14).** Both DS4 rows are marked "re-measure on a clean stamped build"; the
   clean EP-branch measurement is a pending input (ARCH 21:1222; SPEC:231). Owed before U1's G3.
7. **The solo-loop removal's gate coverage (Q7).** U4 deletes the `while (!multi)` solo loop
   (`ds4_main.cpp:2391-2589`) with SCHED-1; the lone-chat speed from every origin (SCHED-2) must be gated at U4,
   not left to a later phase.
8. **The names.csv review schedule.** The design's 3a/3b classification seeds P6 item 5's `names.csv`; the
   behaviour-changing deletions (the 3a "deleted" verdicts: ELASTIC_*, BORROW, LEND_SHADOW, FAT_*, SLOT_*,
   READER*, Yoco/rewind, ~37 debug) are Ken's CFG-3 review rows. Is that review scheduled before the P7 ports
   delete them? (The sibling mm3-hy4 report asked the same; p6-names-classify is deliberately unmerged - "its
   deletions wait for Ken".)
9. **The A9 document is not in this worktree** (`ref/` carries ARCH/DECISIONS/PLAN-migration/SPEC only): the
   design cites A9 2.15 (the ERNIE family split) from ARCH 3's description. Is there an A9 document the ports
   should conform to? (The sibling mm3-hy4 report asked the same.)

## Post-review corrections (REVIEW-RESULT.md, FIX-FIRST)

The review found one blocking finding and eight nits; all are fixed - in two commits to the design
(`74eaf8d154` B1 + N1-N5, `d7f1432121` N7/N8) and this report's own update (N6 + the counts above). B1: the
inventory was built from full-prefix + direct literals only and missed every wrapper-read name - the runtime
reads 416, not 394. The review caught 20 (the 11 STORE_* of --ssd-cache, UMA_FREE/UMA_HEADROOM_GIB, Q8_SHARE,
PREFETCH_SLOTS/MAX/RANK/LOG, ELASTIC_HYST_MB/TAKE_STEP_MB); the fix's own all-shapes extraction found 3 more
the review also missed - HELPER_RECENT_NEED/_WIN/_FILLS, read in the helper Knob loop (ds4_model.cu:17554-17559,
guarded :17497-17499) - so the engine's true read set is 410 and the inventory 417 (416 + the configure-time
HIP_VMM, N2). All 23 are classified (3a 123 -> 127, 3b 271 -> 290; the stale 268 header - N1 - corrected);
the pin is two-directional (engine-reads subset of inventory, every inventory name exactly one verdict);
RESTORE_TAIL is reattributed to its serve reader (N3); the serve-side touchpoints are named where a deletion
must migrate them (N4); the tree-wide tally is redone (N5: 432 full-prefix strings under the design's stated
regex = 414 of the inventory + 18 outside; the review's 433/39 also counts the bare `SAGUARO_DS4_` token and
files the missed names' literals outside - both are inside the corrected accounting). N6: this report's
`ds4_slots.hpp` figure, 950 -> 162 (`wc -l`). N7/N8: the citations piece 1/15/19, U4, R4, R10 carried - each
re-verified against the tree. N9/N10: disclosures/observations, no action. The finding-by-finding mapping,
with the commands that verify each fix, is in `FIX-REPORT.md`.

## Deviation disclosed

The plan says "REPORT-p7-prep-ds4.md untracked" (`PLAN-p7-prep-ds4.md:12`); the run instruction says to write and
commit it. I committed it, following the house precedent this repo's history records repeatedly (the sibling
`REPORT-p7-prep-mm3-hy4.md`, `3edd8fc2b5`, did exactly this; `REPORT-int-p6a.md` `638d0956e5` was "force-added
past the shared info/exclude that names it"). `git check-ignore` reports the shared exclude names this file
(`/data/llm/maya/.git/info/exclude:1763` - git reported the rule's location; the file itself was not read or
modified), so the commit is a `git add -f` of the named path. `DESIGN-p7-ds4.md` is not ignored and was added
normally (nine commits, each named-path, never `git add -A`). The deviation is tracking status only; the content
is the plan's report.

## Rules checked

No SPEC rule was changed (this diff adds two markdown files and touches no code). The rules the design implements
/ cites: MEM-1/3/6/7/8/9/12, CTX-1/3/3a/4/7/8, SCHED-1/2/3/6/7/9/11/12, PERS-1..5, DRAFT-1..3, LIFE-4/5/8/15/16/
I4/I5, OBS-2/3, CFG-1..5, PERF-3/7/8, DET-1/6, VER-4/6 (`ref/SPEC-saguaro.md`); D-001/007/016/025/027/031/034/036
(`ref/DECISIONS.md`); the P7 row + per-engine exit + the P3/P6 item lists (`ref/PLAN-migration.md:277,284-290`).
The gates G2/G3/G4/GM/GS are as `ref/PLAN-migration.md` defines them. Run rules: no GPU/engine/`nvidia-smi`;
worktree containment; relative paths only; named-path commits, never `git add -A`; no `cd`, no `git stash`, no
`pkill -f`/`pgrep -f`; `scratch/` for every temp file (gitignored); no sub-agents; no questions asked; no
`Co-Authored-By`/`Claude-Session`/`Assisted-by` lines.
