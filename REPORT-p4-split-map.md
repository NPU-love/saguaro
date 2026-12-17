# REPORT-p4-split-map - the P4 prep: the map for splitting generate.cpp into the ARCH units

PLAN-p4-split-map. Base: `int-14b` (`8136ddd990`). Host: mortar. **CPU only - analysis + one tool, no engine code
moved, no GPU.** This job produces the blueprint P4 (PLAN-migration "P4 - QFN `main()` split into runtime units",
1.4.1) executes; it moves nothing.

## 1. What changed

Three deliverables, two commits, plus this report:

1. **`docs/dev/P4-SPLIT-MAP.md`** (deliverable 1 + deliverable 3). Every region of
   `engines/qfn/src/program/generate.cpp` assigned to ONE target ARCH unit, with the state it reads/writes, its
   cross-unit callers/callees, and the P3 job editing the same region now. 91 regions (R01-R91) spanning
   1-31410 with no gap - R85-R91 and the extended ranges close the review's F1 gaps (17 gaps / 3,406 lines,
   re-verified 0 gaps by parsing the 91 rows; see FIX-REPORT.md). Section 4 is the explicit state-struct list
   (deliverable 3), shared mutable state first.
   Section 6 is the move order (one reviewable unit per commit; P3-collision moves last). Section 7 previews the
   riskiest 5 regions (full reasoning in section 4 below).
2. **`tools/gen_region_map.py`** (deliverable 2). Prints the CURRENT line ranges of the map's anchors as
   generate.cpp moves, so the map is re-checked, not re-derived. Plus **`tools/test_gen_region_map.py`** (its unit
   test).
3. **`ref/P3-JOBS.md`** (support for deliverable 1's P3 column). The P3 jobs and the generate.cpp regions they edit,
   reconstructed - see the open question in section 6. **Untracked, the house way** (`ref/` is in the shared
   `info/exclude`, line 39, like the existing `ref/ARCH-saguaro.md` / `ref/PLAN-migration.md` / `ref/DECISIONS.md`).

No engine code moved. `serve/qfn_engine.py` untouched (the generator rule is moot - nothing built, nothing owed to
`tools/saguaro/extract_qfn_engine.py`).

## 2. Files

| File | Status | What |
|---|---|---|
| `docs/dev/P4-SPLIT-MAP.md` | committed (`3272bf43a9`, F1 fix extends it) | the region map (91 regions), the state-struct list, the move order, the riskiest-5 preview |
| `tools/gen_region_map.py` | committed (`b4d37245c0`) | the anchor re-finder / range printer |
| `tools/test_gen_region_map.py` | committed (`b4d37245c0`) | its unit test (24 tests) |
| `ref/P3-JOBS.md` | **untracked** (house way; `ref/` gitignored) | the reconstructed P3 job scope + collision ranges |
| `REPORT-p4-split-map.md` | this file (force-added past the shared exclude naming `REPORT-*.md`, line 1595, the house way) | the report |
| `scratch/p4/*.py`, `scratch/p4/*.txt`, `scratch/p4/regionmap.out` | untracked (scratch/, gitignored) | the analysis scripts, the lambda/globals extraction, the tool's sample output |

## 3. The shape of generate.cpp at this base (what the map is built on)

- 31,411 lines; `main()` is 3289-31410 (~28.1K lines). 396 named lambdas in `main()`, 204 flags, ~320 `getenv`.
- The anonymous namespace (241-3288) holds the free helpers (~60 functions), the file-scope types
  (`Options` 684-1114, `Turbo` 1527, `Drive`/`SplitDrive`, `StageServe`/`StagePools`, `GpuStage` 1954-1977,
  `CheckpointPool`, `StageThreads`) and the file-scope globals (`g_turbo_*`, `g_req_vram_free_mib`, `kVramSafeMib`,
  `g_last_h2d_gbps`, `g_warm_thr`, `g_vl_slot_backed`).
- ARCH's own counts (31,038 lines, `main()` 3282, 438 lambdas) are an older base; every range in the map is
  re-anchored at this base and re-finder-able with the tool.
- The big shared mutable state is `main()`-local and captured `[&]` (the map calls out the fields each region
  touches): `Options o`, `GpuStage` (per GPU), `BSlot`/`bs` (per batch slot), `SessionState ss` + `bslot_ss`,
  `StageServe`/`StagePools`/`Drive`, `StdinShared`, `CheckpointPool`, the adaptive-residency bundle (`host_res`,
  `profile`, `heat`, `pending`, `astate`, `aswaps`), `xcache`, `stages`. Section 4 of the map lists each with its
  owner unit and whether P4 must split it.

## 4. The riskiest 5 regions, and why

(The plan asks for these explicitly. Region ids and ranges are the map's, at this base.)

### 4.1 R54-R58 - the give-way / slot-fit / admit / grow zone (G:17342-18625)

The single most collaborative and most speed-sensitive zone. Why it is riskiest:

- **Double P3 collision.** `p3-grow-path` (the plan's own range ~G:17739-18625) AND `p3-foreign-pressure` both edit
  it (`ref/P3-JOBS.md`). `slot_fit` 17740, `slot_admit_fit` 18451, `slot_grow_or_end` 18582, `copy_to_slot` 18619 are
  the ARCH 3 model seams; `kvg_ensure` 10876 and `slot_pregrow_start` 26907 are the grow/pregrow path.
- **It is where P3's libraries first meet the engine.** `p3-broker-lib` (`mem::Broker::grow`, `external_pressure`,
  `regrow`) and `p3-claims-lib` (`conv::ClaimBook`) are header libraries under `runtime/` that `main()` does not call
  yet; P4's M15-M17 are their first consumer wiring. A move here changes which code path serves a grow, so it is a
  G1 + G3 move (it can move speed), not G0.
- **It is partly slated for deletion.** `give_floor` (17084) and the refusal texts (near 18224-18227) are deleted by
  `p3-delete-solo` (PLAN-migration P3 item 13). So the region is simultaneously moved, rewired to the broker/claims,
  and shrunk - three changes overlapping.
- **The give-way order is pinned** (MEM-7 / D-002, `giveway_order_test`). A move that reorders or re-times a give can
  break the pin or the `mem.give{...}` log contract.

### 4.2 R17 `GpuStage` (1954-1977) + R51 `BSlot` (16611-16665) - the two structs that must split

- **A split is a change, not a move.** PLAN-migration P4 item 1: "moves separate from changes." `GpuStage` spans four
  units (model: `wt`/`dense`/`head`/`ss`/`sp`; experts: `cache`/`profile`/`d_res`/`d_ram`; exec: `stream`/`ver`/
  `adapt_*`) and `BSlot` spans two (conv: `ids`/`checks`/`imgs`/`turbo`; sched: `active`/`stop`/`x`/`p`/`produced`/
  `draft`). Breaking each into per-unit structs is a change that needs its own commit AFTER the move, and it ripples
  through every lambda that captures them (`[&]` everywhere).
- **Thread ownership** (ARCH 2.1): a wrong field ownership creates a reverse dependency (the layering lint fails it)
  or a data race (a field written by two threads). `GpuStage.adapt_*` and `BSlot.draft` are touched off the sched
  thread; the split must keep the ownership table honest.
- These are the two biggest shared aggregates; getting them wrong propagates to most of the other 82 regions.

### 4.3 R76 - the main serve loop (G:24593-25385)

- **The dispatch hub.** It calls `try_next_line`, `decode_turn`, `adm_run`, `pump`, the admission `admit`; it cannot
  move until everything it calls has a home (so it is M6's loop shell early, but its dispatch body settles late).
- **Three P3 jobs touch it.** `p3-delete-solo` (the BGEN -> GEN 1 rewrite, G:24408-24427 at the plan's base),
  `p3-displace-policy` (the victim/dispatch order), `p3-line-protocol` (the BPAUSE/BRESUME/BWAIT heartbeats).
- **It owns the command-queue interaction** (`StdinShared`, the stdin reader thread) and the decode/admit interleave;
  moving it risks changing scheduling order - a behaviour change, not a move.
- It sits inside a 28K-line `main()`; lifting the loop out of the load/setup code around it is delicate (the loop's
  locals are load-time locals today).

### 4.4 R49 + R66 + the VLEND/VRECLAIM half of R47 - the vision loan (G:16273-16490, 20483-20720, 3258)

- **`p3-vision-loan-engine` is still landing.** D-031: the planned peak is counted inside the guarantee at load; at an
  encode the broker lends the bytes (`lend` with `reclaim = encode_end`); during an encode the loan is NOT reclaimable
  and a K/V growth needing it waits (`wait_vision`, counted `saguaro_wait_vision_total`, heartbeats); an overrun is
  absorbed from the table in order.
- **The loan state is shared** between the lend-command reader (`g_vl_slot_backed` 3258, the VLEND/VRECLAIM lines read
  on the stdin reader thread 15753-15766) and the encode path; the reclaim/quiet-point semantics (ARCH 2.3, the
  broker's `note_quiet`) are the one named exception to MEM-5. Getting them wrong means use-after-free of the lent
  bytes or a stall.
- It straddles serve/ (the VLEND/VRECLAIM lines), mem/ (the loan) and the vision encode. M18 waits for
  `p3-vision-loan-engine`.

### 4.5 R32 + R77-R80 - the solo path (G:7642-7800, 25386-27921)

- **Slated for DELETION.** `p3-delete-solo` (PLAN-migration P3 item 13) deletes the solo session, `solo_vram_fit`
  (field 7737, lambda 17795), and the refusal texts. P4 spending a move restructuring code about to go is wasted work
  and risks a merge collision with the deletion. The map sequences it LAST (M20), after confirming the deletion and
  moving only the survivor.
- **It is the default serving path.** `--batch 1` / single-conversation is what the server runs by default; if the
  deletion does not remove it cleanly, the surviving solo behaviour must be byte-identical (G1).
- **It interleaves with the batch path** inside the serve loop (R76), and `solo_vram_fit` is assigned at 17795 -
  inside the R54-R58 grow-path collision zone - so the solo path straddles both the deletion and the P3 collision.

## 5. The move order (summary; full table in the map, section 6)

One reviewable unit per commit; moves separate from changes; G0 per commit where flags are unchanged, else G1 + G3
per 3-4 commits. Moves touching a P3 region are LAST (after that P3 job lands), per the plan and D-017 (P3 before P4).

- **Wave 0** (before P4): P3's libraries (`mem::Broker`, `conv::ClaimBook`, the displace policy) already under
  `runtime/`, `main()` not calling them. P4 is their first consumer. No P4 move here.
- **Wave 1 - leaves, no P3 collision** (M1-M5): `config/` (the `Options` parse + the env readers), `platform/` (the
  host/IO/PCIe probes), `obs/` (telemetry, stall report), `turbo/` (the registry), `gpu/` (the device glue). These
  unblock everything and carry no P3 risk.
- **Wave 2 - the five named units, dependency order** (M6-M10): `serve/` (the line protocol) and `conv/` (the
  conversation state) before `spec/` (the drafters) and `sample/` (the head + sampler + verify) before `sched/` (the
  step loop + admission + ReadPipeline), since `sched/` calls the others. The non-colliding conv/spec/sample moves go
  now; the P3-collision call sites move but the grow logic waits.
- **Wave 3 - support units** (M11-M14): `model/` (weight bind, prefill seam), `exec/` (the split search + the CPU
  lane), `experts/` (the cache + residency + adaptive tier), `mem/` (the non-P3 loans + chunk plan).
- **Wave 4 - AFTER the named P3 jobs land** (M15-M20): the give-way (M15), the admit/grow/pregrow (M16), the
  copy/yarn (M17), the vision loan (M18), the pressure tick (M19), the solo-path deletions (M20). These are G1 + G3.
- **Wave 5 - the residue** (M21): `app/` - `main.cpp` ~100-200 lines, what is left when every lambda has a home.

Sequencing: M1-M5 -> M6-M10 -> M11-M14 -> **P3 lands** -> M15-M20 -> M21.

## 6. Tests run and their results

CPU only, one module at a time, the plan's named module only:

| What | Command | Result |
|---|---|---|
| the region-map tool's unit test | `/opt/llm/saguaro/.venv/bin/python -m unittest tools.test_gen_region_map -v` | **Ran 26 tests, OK** (find_definitions per kind; block_end nested/one-line/string-brace/comment-brace/struct/func/no-block; resolve lambda/lit/forward-decl/real-struct/func; manifest R01-R91 unique + known kinds; real-file smoke main/pump/slot_admit_fit/GpuStage/BSlot; CLI --check rc 0 + --check --json rc 0 (real file) / rc 1 (missing anchor, the N2 fix) + --region R57 --json). Re-run after the F1/N2 fixes: 24 -> 26 tests |
| the tool re-checks the whole map | `python tools/gen_region_map.py --check` | **rc 0, 0 MISSING** - all 91 anchors resolve in generate.cpp |

Anchor spot-checks (16, all at their cited lines): `main` 3289, `slot_fit` 17740, `slot_admit_fit` 18451,
`slot_grow_or_end` 18582, `copy_to_slot` 18619, `regroup` 19482, `pump` 19558, `persist_slot` 19947,
`stage_prefill` 20945, serve loop `for(;;)` 24593, `BSlot` 16611, `GpuStage` 1954, `StdinShared` 15689, `xcache`
8648, `kvg_ensure` 10876, `give_top` 17342. The tool's brace extents match the map's region starts; `adm_multi_run`
22654-23601 genuinely nests `make_piece`/`queue_pieces`/`finish` (verified against the source).

No other test modules were run (the plan names none). No build, no engine, no GPU.

## 7. GPU work left to the manager

**None owed by this job.** It is analysis + a Python tool: no engine code moved, no CUDA/HIP build, no test binary,
no `nvidia-smi`. The map's future P4 moves (M1-M21) will need the card gates PLAN-migration P4 names (G0 per commit
where flags are unchanged, else G1 + G3 per 3-4 commits; Windows clang-cl; the Mac gated) - those belong to the P4
executor, not this prep job.

## 8. Open questions

1. **`plans/arch-next/p3/*/PLAN.md` is absent** from this worktree AND its git history. The P3 PLAN files were
   untracked on the P3 branches (the branch reports say so: "PLAN-p3-claims-lib.md and ref/ stay untracked"). The
   plan said "copy what you need into ref/", but there was nothing to copy. `ref/P3-JOBS.md` is therefore RECONSTRUCTED
   from `ref/PLAN-migration.md` P3 items 1-14 + the P3 branch REPORTs read with `git show`
   (`p3-broker-lib`, `p3-claims-lib`, `p3-line-protocol`, `p3-displace-policy`, `p3-unloaded-wait`,
   `p3-vision-scale-server`) + their commit messages. **The manager should confirm the job names and the collision
   ranges against the real plans** - especially `p3-grow-path`'s exact range (the plan gives ~G:17739-18625; the map
   uses it) and whether `p3-foreign-pressure` / `p3-vision-loan-engine` touch any region the map assigns elsewhere.
 2. **The map groups 396 named lambdas into 91 regions** (R85-R91 added by the review's F1 fix). A few small helpers
    share a region with a note; a move may split a region if its unit assignment forces it. The map is a planning
    tool, not a cage.
3. **`Options o` is read by nearly every region.** M1 (`config/`) must land first and cleanly, or every later move
   re-plumbs the options read. The ~320 `getenv` reads move to `config/` in P4 without classifying the names - the
   classification is P6's job (D-005, `names.csv`).
4. **ARCH's line cites are an older base** (31,038 lines; `main()` 3282). The map re-anchors at this base (31,411;
   `main()` 3289); `tools/gen_region_map.py` re-finds the anchors as the file moves, but the manifest in the tool is
    a copy of the map's anchors - if the map's anchors change, change the manifest with them (the test pins R01-R91).
5. **The solo path's fate.** The map sequences it last (M20) pending `p3-delete-solo`. If the deletion does not land
   (or lands partially), the solo path's regions (R32, R77-R80) need a real move, not a deletion - the map's M20 note
   should be revisited then.

## 9. Rules checked / constraints honoured

- **No GPU:** no CUDA/HIP build or test binary, no engine, no `nvidia-smi`. CPU only.
- **Worktree containment:** no path outside the worktree read, listed or written (the only gitdir access was git's
  own shared-gitdir resolution via `git check-ignore`/`git status`; the scratch analysis scripts and the tool's sample
  output are under `scratch/p4/`). Relative paths only; no `cd`, no `cd ..`, no `git stash`, no `git add -A`, no
  `pkill -f`/`pgrep -f`.
- **Commits:** one per numbered step (`3272bf43a9` the map, `b4d37245c0` the tool + test), `git add` of the named
  files only; this report force-added past the shared exclude naming `REPORT-*.md` (line 1595), the house way. No
  Co-Authored-By / Claude-Session / Assisted-by lines.
- **Tests:** the plan's one named module (`tools.test_gen_region_map`) run once, one at a time, on the venv python.
- **No sub-agents; no questions asked** (unattended); decided and carried through every step.
- **`serve/qfn_engine.py` untouched**; nothing built, so no `tools/saguaro/extract_qfn_engine.py` owed.