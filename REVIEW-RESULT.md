# REVIEW-RESULT - p7-prep-mm3-hy4 (1.4 P7 prep: MM3, Hy4, IK2 and Ling onto the runtime - design only)

MERGE-WITH-NITS

Read-only review of `git diff 0befbe9e0d7daaf3f13a1dc551460d29534b091e..HEAD` (base int-p5b, tip
`3edd8fc2b5`; 6 commits, 2 new files, +739/-0) against PLAN-p7-prep-mm3-hy4.md and
REPORT-p7-prep-mm3-hy4.md. Every load-bearing claim below I re-verified myself in this worktree with
read-only scripts under `scratch/` (verify_review.py ~290 file:line/count checks, investigate.py,
investigate2.py; logs kept) - nothing taken on the report's word alone. No code, no GPU, no engine, no
`nvidia-smi`; the plan names no test module, so no test module was run (see "Tests"). The brief's
`plans/arch-next/SPEC-saguaro.md` path is absent from this worktree (no `plans/` dir); the tree's spec
is `ref/SPEC-saguaro.md` - same note the int-p5b review carried.

## What the diff is

Six commits, two new markdown files and nothing else: `DESIGN-p7-mm3-hy4.md` (578 lines) in five
named-path commits (`84e17c9c11` header + MM3, `44d46f5e7c` Hy4, `a7e358f275` IK2, `1c3b5b49c4` Ling +
cross-engine + the manager-owed GPU list, `e5b9f9258b` the switch-count correction), then
`REPORT-p7-prep-mm3-hy4.md` (`3edd8fc2b5`). No source, build, test, `ref/`, `tuning/` or generated file
touched (`git diff --name-only` over the range: exactly the two md files). The plan is design-only
("No code changes", PLAN-p7-prep-mm3-hy4.md:11) and names no test module; the report says the same
(REPORT:91-99) - accurate.

## Findings

### Blocking

None. No code changed, so no correctness bug, no behaviour change (feature ON or OFF), no lock/thread/
stdout question, no generated-file question and no test question can arise from the diff itself. Every
numbered plan item is delivered (the table below); no test was changed from answered to refused or any
assertion weakened (no test is touched); no required item is absent or postponed by the coder. The five
findings below are all design-/report-document accuracy nits - none changes a unit, gate, owner,
dependency or ordering conclusion.

### Nits / observations (non-blocking)

- **F1 (the largest; design accuracy) - the MM3.3 "cover every name" claim is false.**
  `DESIGN-p7-mm3-hy4.md:171-174` claims "~60 distinct `mm3::env("MM3_*")` reads in `src/mm3` ... the
  groups above cover every name". Re-counted: **70** distinct `env("MM3_*")` reads (not ~60), and the
  union of env reads + `SAGUARO_MM3_*` comment literals is **85** distinct names. The MM3.3 table
  (`DESIGN:164-169`) names ~50 of them; **35 actual names are not named**, one of those (`KV_HOST_`)
  covered by the table's prefixed `MM3_KV_HOST_` mention, so 34 truly. ~20 fall under the table's
  category catch-alls (the profiling/dump/check row's "profiling / dump / check switches become
  obs/log topics", the `MSA_*` wildcard, the elastic-budget family), leaving **~15 with no
  classification home at all** - including the mechanism switch **`MM3_PEER`** (peer/TP-shaped: the
  IK2.3 table classifies `PEER` as "Deleted - mechanism replaced by an owner", `DESIGN:394`; MM3's has
  no row, though MM3-1 moves the TP path to `exec::Plan`/`Comm`), plus `GRAPH`, `CONF`, `NSYS`,
  `PROMOTE`, `PROMPT_CPU`, `SAMPLED_DRAFTS`, `SIDE`, `TOPK`, `FULL_LOGITS`, `LOAD_DROP_PAGES`,
  `TP_HOST_ROUTER`, `TP_OLD`, `TP_PIPE`, `LANE_OLD`, `VISION_F16`. Of the six real `MM3_TP_*` reads the
  table names only `TP_EXTRA`. The correction commit `e5b9f9258b` revised the count (~55 -> ~60) but
  kept the "cover every name" sentence. Hy4.3 and IK2.3 have per-name gaps too (Hy4: 76 of 191 names
  not named by name - `PROF`, `VISION_F16/F32/FP16`, `LATE_FILE/LATE_MB`, `STREAM/STREAM_PIPE`,
  `SUM_PER`, `FUSE`, `ROUTE/ROUTE_FILE`, `SPARSE/SPARSE_SUB`, `HC_ONE`, `GROUP_SERIAL`, `FFN_FORK`,
  `IX_FORK`, `LAST_ALONE`, `NO_WARMUP`, `Q4X_FILE`, `HOT_SEED`, `LEND_FAULT`, `MTP_EAGER/FULL/SYNC`,
  seven `DRAFT_*` tuning names, many `TP_*`; IK2: 42 of 222 non-metal names - `GRAPH`, `SCAN`,
  `LOOKUP/LOOKUP_MATCH/LOOKUP_WIDTH`, `PF_*`, `PREFETCH`, `WIN_PROF`, `TIER_ORDER`, `MV`, `CAND`,
  `DENSE`, `BLOCK`, `FAST`, `LOGITS_OUT`, `ROWS_R`, `LT_STORE`) - but their stated claim is family-level
  ("the groups below cover every family, the per-name rows are P6 item 5's `names.csv`", `DESIGN:274-275`,
  `384-385`) and it broadly holds (the `PASCAL*`/`RDNA*`/`XE_*`/`PA70*` arch families via wildcards).
  Ling.3 is exact: 7/7 (`DESIGN:497-505`). Why not blocking: item 3 is delivered for all four engines -
  the three-way classification exists and every behaviour-changing deletion the report flags for Ken
  (REPORT:126-130) is classified; the per-name rows are explicitly P6 item 5's `names.csv` by the
  design's own contract; no unit/gate/owner conclusion rides on the tail. Remediation: correct
  `DESIGN:171-174` (the ~60 and the "every name" claim) and add the missing names - `MM3_PEER` first -
  before P6 item 5 seeds `names.csv` from this table.
- **F2 (design accuracy) - the allocation counts are substring counts, not call-site counts.**
  `DESIGN:89` (MM3 "54 `cudaMalloc`, 51 `cudaHostAlloc`, 13 `cudaHostRegister`"), `DESIGN:217` (Hy4
  48/45/19 + 2 `hipMalloc`), `DESIGN:332` (IK2 27/109/16 + 5 `cuMemCreate`), `DESIGN:451` (Ling
  18/9/4 + 2 `cuMemCreate`) reproduce exactly as case-sensitive **substring** counts over `src/<engine>`
  - which also match flag identifiers (`cudaHostAllocMapped`, `cudaHostAllocPortable`; e.g.
  `src/ik2/ik2_main.cu:7486,7488`, `src/mm3/mm3_tp.cu:665-667`) and comment mentions (e.g.
  `src/mm3/mm3_model.cu:443,448`). Word-boundary call sites: MM3 40/16/7, Hy4 28/34/9/2, IK2 27/50/7/5,
  Ling 17/3/2/2; in mm3 the direct `cudaHostAlloc(` call syntax is 11 of the 51. The report's claim that
  "the allocation counts" were checked against the tree (REPORT:96-98) therefore holds only as
  substring counts. The conclusion the rows carry ("raw calls, no owner tags") is unaffected, and the
  cited example lines (`mm3_model.cu:236,259-260,288,351`) are genuine `cudaMalloc` call sites - checked.
- **F3 (report accuracy) - the disclosed deviation's mechanism description is wrong.**
  `REPORT:149-152`: "The shared `info/exclude` names this report file ... the commit is a `git add -f`
  ... (git reported the rule's location ...)". Verified now: `git check-ignore -v
  REPORT-p7-prep-mm3-hy4.md` -> rc 1, **no rule names it** (I did not read the exclude file; git's
  check-ignore reported it: the shared exclude names `PLAN-p7-prep-mm3-hy4.md` at its line 1766 and
  `REVIEW-BRIEF.md` at :41; earlier reports are named individually and are still ignored -
  `REPORT-p5-legacy-driver.md`, `REPORT-p4-windows-clang-cl.md` - but nothing names this one). Both
  plan and brief are untracked+ignored; DESIGN and REPORT are tracked. So the `-f` was unnecessary and
  "the exclude names this report file" does not hold (commit message `3edd8fc2b5` repeats it). The
  deviation itself - committing the report against the plan's "untracked" note - is justified by the run
  instruction ("until its report is committed") and the house precedent (`8c3a6e0f65`, `9e355faa83`,
  `6770327598`, `2f7dcfaa93` all record the same deviation and force-add; verified they exist and say
  so). Tracking status only; the content is the plan's report.
- **F4 (design accuracy) - citation off-by-ones and ordering** (each verified against the tree; none
  changes a conclusion): `DESIGN:102` cites `kSlotKeepReuse` at `mm3_slots.hpp:21` - it is at `:20`
  (`:21` is blank); `DESIGN:244-245` quotes "the same numbers bit for bit" at
  `src/hy4/ds4/ds4_iq_cpu.cpp:1` - the quote is at `:3` (header block `:1-4`); `DESIGN:505` cites
  `SAGUARO_LING_HIP_VMM`'s configure-time check at `ling_vmm.hpp:6-8` - the mention is at `:5` (the
  `#elif` at `:135`); `DESIGN:90` pairs "resv and icv" with `mm3_model.cu:117,129` - `:117` is `icv`,
  `:129` is `resv` (swapped); `DESIGN:332` cites "the experts all in pinned host RAM
  (`ik2_main.cu:9-11`)" - the phrase is at `:8` (the bullet runs to `:11`); `DESIGN:339` attributes
  `SAGUARO_IK2_SLOT_DIR` to `ik2_convs.hpp` - the `getenv` read is at `ik2_main.cu:15233` (the other
  `SLOT_BG`/`KEEP`/`KEEP_GB`/`SLOT_MIN`/`SLOT_GB` names are in `ik2_convs.hpp` - checked); `REPORT:10`
  says the design is "576 lines" - it is 578.
- **F5 (design accuracy) - the raw-alloc allowlist premise.** `DESIGN:112-113` (MM3-1: "the
  `tools/lint/raw_alloc_allow.txt` entry for `src/mm3` is removed") and `DESIGN:89` ("raw-alloc
  allowlist entry removed at P7") assume an entry exists today. `tools/lint/raw_alloc_allow.txt` says
  "(no active entries)" and its scope is paths "under `engines/`" (header :4-5) - no entry for
  `src/mm3|hy4|ik2|ling` exists (nor could one under the current scope); the file's own header says each
  engine "joins at its P7 port with an entry that names its phase". The design follows the plan's exit
  wording (`ref/PLAN-migration.md:287`: "the engine's raw-allocation allowlist entry removed"), but the
  join-then-remove sequence should be stated (there is no entry to remove at unit start).
- O1 (observation, pre-existing, out of this diff's scope): `CMakeLists.txt:2468` is a stale comment -
  it points at "the MAYA_ENABLE_SYCL-gated icx block" "below in this file", but `MAYA_ENABLE_SYCL` and
  the icx block no longer exist in the file (the P1 item 2 deletion; `grep` over the file: one hit, the
  comment). This actually corroborates the design's "SYCL target deleted ... no SYCL CMake target
  remains" (`REPORT:52-57`), which I verified: `246f15fe56` + `849edb421f` are ancestors of the base,
  `include/maya/sycl_compat` is gone, no `maya-ik2` target, the 19 `MAYA_USE_SYCL` hooks in `src/ik2`
  are the kept seam as claimed.
- O2 (observation): the design's "924 diff lines" for the `src/hy4/ds4` divergence (`DESIGN:224,237`)
  reproduces exactly as the plain `diff` output's total line count (839 changed markers) - the diverged-
  copy claim holds under that reading; the figure is a diff-output line count, not a changed-line count.

## Checks (the brief's list, each verified in this worktree)

- **Correctness bugs**: no code in the diff, so none in code. The design's factual claims were re-checked
  at ~290 points (scripts + logs under `scratch/`); the load-bearing ones hold - see the next section.
  The five document-accuracy findings are F1-F5 above.
- **Behaviour with the feature OFF unchanged**: N/A - the diff changes no code, no config, no generated
  file; there is no runtime behaviour to change. `serve/qfn_engine.py` is 0-line over the range (and the
  generator route is inapplicable in this tree anyway: `tools/saguaro/extract_qfn_engine.py` and
  `engines/qfn/serve` are absent - same state the int-p5b review recorded).
- **Locks / threads / stdout line interleaving**: N/A - no code, no new lock, thread, print or I/O.
- **Generated files**: none touched. The only generated-shaped files in the tree the design cites
  (`tuning/*.toml`, `config/env_reads_allow.txt`, the wire codecs) are untouched - the diff is two md files.
- **Tests that really exercise the change**: no code change and no test touched; the plan names no test
  module, so none was run (the report's "None" at REPORT:91-99 is accurate). The tests the design cites
  as future gates exist: `src/kernels/cpu/native_rows_exact_test.cpp`, `expert_parity.cpp` (Hy4-1's G2
  pair, `DESIGN:244-246`). The report's GPU/card tests owed to the manager (REPORT:101-117: G2 KL per
  engine, G3 PERF-3 rows clock-locked interleaved, G4 save/restart/restore incl. the TP <-> layer-split
  cross-restore and the Ling 1M smoke, GM VER-4, GS stamp, AVX1 parity on mangonel's E5-2660 v2,
  Windows clang-cl builds) match the gates `ref/PLAN-migration.md:63-72` defines and the per-engine exit
  at `:284-290` - complete and consistent.
- **No paths outside the repo, no secrets**: scanned both new files for absolute-path and key/secret
  patterns - clean (the only "token"-shaped hits are "a token's routed experts" and `DRAFT_TOKENS`,
  false positives). The design cites no path outside the worktree; the one external reference (the A9
  document) is flagged as absent from the tree by the report's own open question 3 (REPORT:131-133) -
  confirmed: no A9 doc is tracked, though `ref/ARCH-saguaro.md` cites A9 2.1/2.3/2.4/2.6/2.8/2.9/2.14/2.15.
- **Plan conformance**: the table below; no PLAN-UPDATE or RCA file exists in the worktree and the plan
  names none, so the binding set is the plan's own clauses.
- **House hygiene**: no `Co-Authored-By`/`Claude-Session`/`Assisted-by` lines in any of the six commit
  messages (checked over the range); each commit is a named-path add of the one file it names (`git show
  --stat`: DESIGN commits touch only `DESIGN-p7-mm3-hy4.md`, `3edd8fc2b5` only the report); the report's
  "Rules checked" line is present (REPORT:155-161).

### Verified-correct highlights (re-checked by me, not taken on report)

- **kParMax cluster**: `kParMax = 8` at `src/ik2/ik2_main.cu:8639`, the `--parallel` clamp at `:12210`,
  the fixed `[kParMax]` step buffers at `:8774-8788`, the `par_step` bound at `:9013`, the row-fit
  arithmetic at `:15655`, the per-row arrays at `:16469` - all present as cited. The design's disclosure
  that `ref/ARCH-saguaro.md:1101`'s `:8653` is the stale figure is correct (ARCH does say 8653; this
  tree's line is 8639).
- **The three-consumer lane merge**: `CMakeLists.txt:1540-1542` is exactly the `_ik2_lane_sources` line
  (`ik2_lane.cpp` + `hy4_lane.cpp` + `src/hy4/ds4`'s two rows); `src/ling/ds4_gguf_cpu.hpp` redirects
  its include to the hy4/ds4 copy; `src/hy4/ds4/ds4_iq_cpu.cpp` has diverged from `src/ds4/ds4_iq_cpu.cpp`
  (839 changed lines; the "924" is the plain-diff output count, O2).
- **Three hand-rolled TPs**: `TpEngine` (`src/mm3/mm3_tp.hpp:1-9`, `load/forward` at `mm3_tp.cu:3439-3440`,
  `state_save/state_load` at `:3510-3511`, the bl5 cross-restore quote at `mm3_state_gate.hpp:14-20`);
  Hy4 `Crew`/`Summer` (`hy4_tp.hpp:1-12`, `hy4_tp.cpp:39,116,230-319`); IK2 `--tp`/EP
  (`ik2_main.cu:278-279,381-387,437-450`, `ik2_kernels.cuh:246`).
- **Four saves**: MM3 `SlotStore` (`mm3_main.cpp:455`, `SAGUARO_MM3_SLOT_DIR` at `:939`); Hy4 conv2
  (`hy4_main.cpp:1258`, `BgWriter` at `:772-788`); IK2 conv table on the shared
  `session_cap`/`bg_writer`/`exit_save` (`ik2_convs.hpp:23-26,97-106`); Ling `.lingrp`
  (`ling_main.cu:1139-1218`); `ref/ARCH-saguaro.md:841` does count seven save implementations and four
  `SAGUARO_*_SLOT_DIR` names.
- **Switch counts**: Hy4 191 distinct `SAGUARO_HY4_*` (design "~190"), IK2 231 total / 222 non-metal /
  14 metal (design "~230", report "~231"; metal correctly out of scope per `ARCH:1103,1124-1126`), Ling
  7/7 exact. MM3 is the F1 case (70 env reads vs "~60").
- **Runtime-library state**: only `runtime/mem` (`Ledger` at `ledger.hpp:58`, the "P3's DeviceArena
  fills it" notes at `:126,:180`, the pure `Planner`), `runtime/wire` and `src/gpu/fake` exist; the four
  `tuning/*.toml` carry class trees with "No [[row]] entries" comments and zero real `[[row]]` headers -
  as the design says.
- **Citations into ref/ and serve/**: `ref/PLAN-migration.md` P7 rows at `:279-282` (L x2 / L+M / L+M /
  L; the h ranges match the design's table), exit list `:284-290`, gates `:63-72` (G2 KL <= 1.5x
  base-vs-base floor, G3 clock-locked, G4, GM, GS), `:92` "1.4.4 .. 1.4.10 (one engine each)";
  `ref/ARCH-saguaro.md` `:216` (E5-2660 v2, AVX1), `:1099-1103` (the four port notes), `:1124-1126`
  (Metal stays 1.3.x to P10, S-22), section 17 covers all four engines, and the ARCH 6 "replaced only
  when its P9 step's G3 is at least today's" gate statement; `ref/SPEC-saguaro.md` `:151` (E1, the list
  includes all four engines), `:186` (the no-memory-refusal "Removed:" note the design's MEM-9 cite
  points at), plus the MEM/CTX/SCHED/LIFE/PERS/DRAFT/CFG/PLAT/VER lines the report's Rules-checked cites;
  `serve/models.py` `:9-19` (the four families' settings, Hy4 "no parallel", Ling "one GPU for now"),
  `:56-83` (the context/tested figures); decision IDs D-003/D-015/D-016/D-021/D-027/D-031/D-039 and
  S-22 all exist in the tree's ref/ (D-016 at `ref/PLAN-migration.md:124`).
- **Unit counts vs the P7 rows**: MM3 2 x L, Hy4 L + M, IK2 L + M, Ling 1 x L - each unit's gate and
  deletion list present; the dependency order (Hy4-1's lane merge before IK2-2 and Ling-1) is stated
  consistently in the units, the cross-engine notes and the report's table.
- **Line counts**: `src/mm3` 25,685 tracked lines (design "25,684" - one line off, trailing-newline
  counting); IK2 ~40,808 = 40,813 source-file lines (.cu/.cpp/.hpp/.h/.cuh, excluding .inc/.metal/.txt);
  `mm3_model.cu` 5,896, `mm3_tp.cu` 3,523, `hy4_lane.cpp` 1,067 - exact.
- **The four binaries**: `maya-mm3` (`CMakeLists.txt:1248`), `maya-hy4` (`:1268`), `saguaro-ik2` (`:1548`),
  `saguaro-ling` (`:1755`) - the design's Binary column.

## Plan conformance

Every numbered item PLAN-p7-prep-mm3-hy4.md requires (the plan is one paragraph; its items are its
clauses). No PLAN-UPDATE or RCA is named by the plan, so none was checked as binding.

| # | Item (PLAN-p7-prep-mm3-hy4.md) | Status |
|---|---|---|
| 1 | Read `ref/ARCH-saguaro.md` section 17 (the four engines' port notes) + sections 0-16 (the 1.4 owners), the `ref/PLAN-migration.md` P7 rows and per-engine exit list, `ref/SPEC-saguaro.md` | done - the design's Sources-read header (DESIGN:15-19); content re-verified against ref/ (ARCH 1099-1103/1124-1126/216/841, PLAN-migration 63-72/92/273-290/284-290, SPEC 151/186 etc.) |
| 2 | Read each engine's sources today (`src/mm3`, `src/hy4`, `src/ik2`, `src/ling` - "find them") | done - all four live at those paths; ~290 file:line claims spot-verified by me (the kParMax cluster, the TP/save/lane/elastic entries, the allocation example lines, CMakeLists:1540-1542, the ling include redirect, the serve/models.py and ref citations) |
| 3 | Write DESIGN-p7-mm3-hy4.md (committed), one section per engine | done - 578 lines, five named-path commits (84e17c9c11, 44d46f5e7c, a7e358f275, 1c3b5b49c4, e5b9f9258b); MM3/Hy4/IK2/Ling sections + the cross-engine notes + the manager-owed GPU list |
| 3.1 | Per engine: its runtime-relevant pieces (allocations, K/V, TP/parallel, saves, CPU lane, caps like kParMax) -> 1.4 owner, file:line | done - MM3.1/Hy4.1/IK2.1/Ling.1 tables; owners map to ARCH section 0; every named piece present per engine (kParMax, elastic K/V, TP, saves, CPU lane, caps) |
| 3.2 | Per engine: units in dependency order (the P7 row's L/M count), each with gate (G2/G3/GM) and what it deletes | done - MM3-1/2 (L x2), Hy4-1 (L) + Hy4-2 (M), IK2-1 (L) + IK2-2 (M), Ling-1 (L); counts match PLAN-migration:279-282; gates G2/G3/G4/GM/GS + deletions per unit; Hy4-1 first (the lane merge gates IK2-2/Ling-1) |
| 3.3 | Per engine: its `SAGUARO_<ENGINE>_*` switches classified tuning row / capability / deleted | done - four tables (MM3.3/Hy4.3/IK2.3/Ling.3); Ling 7/7 exact, Hy4 ~190/191 and IK2 ~230/231 counts verified; the per-name rows ride with P6 item 5's `names.csv` per the design's stated contract; see F1 for the MM3.3 "every name" claim and the per-name tail |
| 3.4 | Per engine: risks where a unit needs a runtime piece not built yet, naming the P-phase item | done - N.4 per engine; P3/P4/P8/P9/P10 named; the library state verified (only runtime/mem Ledger+Planner, runtime/wire, src/gpu/fake exist today) |
| 4 | No code changes | done - the diff is exactly two new markdown files; no source/build/test/ref/tuning/generated file touched; `serve/qfn_engine.py` 0-line |
| 5 | REPORT-p7-prep-mm3-hy4.md untracked | done with the disclosed deviation - the report exists and is committed (3edd8fc2b5) against the plan's "untracked" note, per the run instruction ("until its report is committed") and the house precedent (8c3a6e0f65, 9e355faa83); the disclosure's exclude mechanism description is inaccurate (F3: check-ignore shows no rule names the file, so the force-add was unnecessary); tracking status only, the content is the plan's report |

No required item is absent or postponed by the coder; the one deviation (item 5's tracking status) is
disclosed, justified by the run instruction and house precedent, and carries the F3 accuracy nit.

## GPU work owed to the manager

None owed by this diff itself - it is design-only (nothing built, no card-dependent verification owed by
it). The design and report list what the P7 ports will owe when implemented (REPORT:101-117): G2 KL per
engine on the card hosts, the G3 PERF-3 rows (clock-locked, interleaved, 2 loads per arm, the TP/EP and
CPU-lane arms), G4 feature (save -> restart -> restore incl. the TP <-> layer-split cross-restore and the
Ling 1M smoke), GM VER-4 per engine, GS stamp/clean-build, AVX1 parity on mangonel's E5-2660 v2, and the
Windows clang-cl builds per engine. I ran nothing on a GPU, no engine, no `nvidia-smi`.

Rules checked: none touched (the diff adds two markdown files and changes no SPEC rule); the rules the
design implements/cites, checked against `ref/SPEC-saguaro.md`: MEM-1/6/7/9, CTX-3/4/7, SCHED-3/7,
LIFE-I5, PERS-1..5, DRAFT-1/3, DET E1 (:151), CFG-2/3/4/5, PLAT-4/7/8, VER-4, and the P7 rows +
per-engine exit (`ref/PLAN-migration.md:273-290`); VER-6 is the review lint itself; the brief's
plans/arch-next/SPEC-saguaro.md path is absent from this worktree (ids as cited in-tree); review_lint
run on this file: OK.

REVIEW-RESULT.md the only file written and committed (named-path add, replacing the base's int-p5b
review record, which stays reachable in the history); no code edited; no GPU, no engine, no `nvidia-smi`;
no path outside the worktree (the one external fact - the shared exclude's contents - came from git's own
check-ignore resolution, the file itself not read); verification scripts and logs under `scratch/`
(gitignored); no sub-agents; no questions asked; relative paths only; no `cd ..`, no `git stash`, no
`git add -A`; no attribution lines.