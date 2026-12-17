VERDICT: FIX-FIRST

# REVIEW-RESULT - p4-split-map (read-only review; this file is the only one written)

Review of `git diff 8136ddd99080d235aed6b12d7c31070089edbab7..HEAD` (branch `saguaro/q1-p4-split-map`, 3 commits:
`3272bf43a9` the map, `b4d37245c0` the tool + its test, `a7d79f0dce` the report) against `PLAN-p4-split-map.md`
and `REPORT-p4-split-map.md`. Working tree clean; the only file written is this one (it replaces the stale
int-14b-era review it overwrote - that one was tracked at base `8136ddd990`, blob `bf7c384255`, committed by the
house way per its own commit message; `REVIEW-RESULT.md` is named at shared `info/exclude` line 42).
All runs CPU-only: the plan's one named test module (`tools.test_gen_region_map`, run once - **Ran 24 tests, OK**)
plus read-only greps and git reads. No GPU: nothing built, no engine, no test binary, no `nvidia-smi` - the change
is analysis + a Python tool, so no GPU work is owed to the manager (O2).

## Verdict

**FIX-FIRST** - the binding plan-conformance rule (REVIEW-BRIEF.md:9-12): a required plan item missing or
deferred is FIX-FIRST, never a merge verdict, whatever the reason given. Deliverable 1 ("every region of
engines/qfn/src/program/generate.cpp ... assigned to ONE target unit", PLAN-p4-split-map.md:7-12) is not met:
**3,406 lines (10.8%, 17 gaps) of generate.cpp are assigned to no region** - including the entire `Options`
struct (`engines/qfn/src/program/generate.cpp:684-1114`), the largest shared state and the first row of the
map's own state table - while the map claims complete coverage (`docs/dev/P4-SPLIT-MAP.md:279`) and the report
repeats it (`REPORT-p4-split-map.md:14`). And the supporting `ref/P3-JOBS.md` job->region index cites region ids
that contradict the map **in all seven rows** (`ref/P3-JOBS.md:24-33`). Everything else checked out: the tool
works (24 tests OK; all 84 anchors resolve on the real file, `--check` rc 0), the report's 16 anchor
spot-checks and every state-struct range I re-verified are exact (one end off, N1), the citations
(PLAN-migration P3/P4, DECISIONS D-002/D-005/D-017/D-031, ARCH's unit table) are faithful, no engine code moved,
`serve/qfn_engine.py` untouched, no test weakened, commits clean, no secrets, no paths outside the repo. The
fixes are small and scoped (F1, F2); the rest are nits and observations.

## Findings

### FIX-FIRST

- **F1. The map's coverage claim is false: 10.8% of generate.cpp belongs to no region, and the `Options` struct
  has no region row and no move.** `docs/dev/P4-SPLIT-MAP.md:279-281` claims "R01-R84 span 1-31410 with no
  gap"; `REPORT-p4-split-map.md:14` repeats "spanning 1-31410 with no gap". Parsing the 84 region rows gives
  17 gaps totalling 3,406 uncovered lines: **684-1124 (441 - the whole `struct Options`,
  `generate.cpp:684-1114`)**, **7801-8647 (847 - logits alloc, the VRAM report, the prefill-head alias, the
  router copy, the lookahead setup)**, **25821-26408 (588 - the conversation fetch / consider_deep block)**,
  6701-7013 (313), 13801-14101 (301), 7201-7391 (191), 9701-9864 (164), 22758-22905 (148), 10401-10517 (117),
  17941-18020 (80), 17601-17668 (68), 13101-13107 (7), 1637-1638 (2), 267, 283, 17341 (1 each). Consequences:
  (a) the `Options` struct - listed first in the map's own shared-mutable table (`docs/dev/P4-SPLIT-MAP.md:87`)
  - has no region row, and M1 (`config/`, the move that must own it, `docs/dev/P4-SPLIT-MAP.md:303`: "R05, R09,
  R13 + the `Options` parse half of R10/R28") does not list it either, so a P4 executor following section 6
  never moves the file's central shared state as its own unit; (b) two unassigned stretches (17601-17668,
  17941-18020) fall inside the report's own "riskiest zone" G:17342-18625 (`REPORT-p4-split-map.md:57`) and
  inside p3-grow-path's cited range - the collision zone itself has unassigned code (verified content: give-guard
  loans/regions at `generate.cpp:17601-17605`, the cache give-back `env_mib` helper at `:17941-17945`); (c) the
  22758-22905 gap contains the `ms` lambda (`generate.cpp:22758`) that the map itself cites as an R73 anchor
  (`docs/dev/P4-SPLIT-MAP.md:246`). The plan's words are "every region ... assigned to ONE target unit"
  (PLAN-p4-split-map.md:7); the map's own region definition includes "one contiguous block with a single
  responsibility" (`docs/dev/P4-SPLIT-MAP.md:66-67`), which these stretches are. The section-3 caveat ("the end
  is exclusive-ish; re-anchor before trusting it", `docs/dev/P4-SPLIT-MAP.md:69-70`) does not rescue the claim:
  the ranges are stated as explicit numbers, and extending each region to the next region's start would give the
  gaps the wrong units (e.g. 684-1124 would fall to R08's `obs/ + exec/`, contradicting the map's own `config/`
  owner for Options). Fix: add or extend region rows to cover every line (Options needs its own row, assigned to
  `config/` + `app/` per section 4.1, and added to M1), then correct the coverage check
  (`docs/dev/P4-SPLIT-MAP.md:279`) and the report (`REPORT-p4-split-map.md:14`). If new region ids are added,
  update the tool's MANIFEST and the test's R01..R84 pin with them (the report's own open question 4,
  `REPORT-p4-split-map.md:182-184`, says as much).

- **F2. `ref/P3-JOBS.md`'s "P4 regions that collide" column contradicts the map's region ids in every row.**
  The map points at this file as the collision source (`docs/dev/P4-SPLIT-MAP.md:32-33`: "`ref/P3-JOBS.md` names
  the collisions; the move order (section 6) puts them last"), but its job->region index is wrong against the
  map throughout (`ref/P3-JOBS.md:24-33`): p3-grow-path -> "R33-R38 (slot fit / admit / grow / copy), R24 (kvg),
  R48 (pregrow)" - the map puts slot_fit in R55 (`:218`), slot_admit_fit in R57 (`:220`), copy_to_slot in R58
  (`:221`), kvg_ensure in R36 (`:189`), slot_pregrow_start in R78 (`:261`); R24 is `load_control_vectors`
  (`:167`), R33 is the xcache setup (`:186`), R48 is `vram_line` (`:211`). p3-foreign-pressure -> "R34 (give-way),
  R44 (pressure tick)" - the map: give-way R54 (`:217`), ram_pressure_tick R75 (`:248`); R34 is `run_head`
  (`:187`), R44 is `nonfinite_hit` (`:202`). p3-vision-loan-engine -> "R27 (vision lend), R36 (vlen), R41 (lend),
  R43 (adm_loan)" - the map: vl_* R49 (`:212`), vlen_consume R56 (`:219`), lend R66 (`:234`), adm_loan R69
  (`:242`); R27 is main-start (`:175`), R36 is kvg (`:189`), R41 is `session_identity` (`:199`), R43 is
  `rhb_print` (`:201`). p3-delete-solo -> "R06 (solo fit), R34 (give_floor), R49-R54 (solo path)" - the map:
  solo helpers R32 (`:180`), solo path R77-R80 (`:260-263`), give_floor is R53/R54 state (`:216-217`); R06 is
  `pin_blobs` (`:149`), R49-R54 are the VRAM-command/BSlot/telemetry/give-way regions. p3-displace-policy ->
  "R35 (admit), R49 (serve loop dispatch)" - the map: admit R42/R74, serve loop R76; R35 is the chunk plan
  (`:188`). p3-line-protocol -> "R36 (slot lines), R49 (serve loop)" - the map: serve loop R76. p3-unloaded-wait
  -> "R17 (device_poisoned)" - the map: device_poisoned is R26 (`:169`), R17 is `GpuStage` (`:160`). The map's
  own forward column (region -> P3 job) IS consistent (verified on the R36/R49/R54/R55/R75/R77-R80 rows), so
  deliverable 1's requirement holds at the map; but the reverse index the map cites is unusable as written - a
  P4 executor sequencing from it would wait on, or move, the wrong regions. Fix: correct the column to the
  map's ids (the table above gives each row's right targets).

### Nits

- **N1. `GpuStage`'s range swallows `ram_note()`.** The map (`docs/dev/P4-SPLIT-MAP.md:88`, `:160`) and the
  report (`REPORT-p4-split-map.md:74`) say `GpuStage` is 1954-1986; the struct opens at
  `generate.cpp:1954` and closes at `:1977`. Lines 1978-1986 are a blank, two comment lines and
  `static std::string ram_note(...)` (`generate.cpp:1981-1984` - "what a refusal on the RAM guard says it had",
  host-memory telemetry). R17's unit (`model/+experts/+exec (split)`) therefore misattributes nine lines of a
  telemetry helper that belongs with `obs/` (beside R21's `stall_report`/`mem_mark`) or `platform/`. The anchor
  itself (1954) is correct and re-anchorable; only the stated end is wrong.
- **N2. `gen_region_map.py --check --json` always exits 0.** The missing-anchor count and the exit-1 live only
  in the non-JSON branch (`tools/gen_region_map.py:280-295`); with `--json`, `--check` is silently ignored even
  though the docstring presents `--check` as the CI re-check (`tools/gen_region_map.py:25`). A CI combining the
  two flags passes on missing anchors. Fix: compute `missing` in both branches (or refuse the combination).
- **N3. "31,411 lines" is off by one everywhere.** `docs/dev/P4-SPLIT-MAP.md:6` and `:373`,
  `REPORT-p4-split-map.md:40`, `ref/P3-JOBS.md:17`, and both step-1/step-3 commit messages say 31,411 lines;
  the file is 31,410 lines (31,410 newlines, trailing newline present - counted). `main()` 3289-31410 (~28.1K
  lines = 28,122) is right.
- **N4. Four anchors are cited under regions whose stated ranges do not contain them** (the anchors themselves
  are all real, verified): `g_warm_thr` (3023) under R26 3079-3288 (`docs/dev/P4-SPLIT-MAP.md:169`; the line is
  inside R25's 2774-3078, `generate.cpp:3023`); `ms` (22758) under R73 22906-23601 (`:246`; the line is inside
  the 22758-22905 coverage gap, `generate.cpp:22758`); `take` (5636) under R28 3850-5600 (`:176`; inside R29's
  range, `generate.cpp:5636`); `gdn_snapshot_bytes` (6073) under R29 5600-6072 (`:177`; R30's first line,
  `generate.cpp:6073`). The "anchor .. next anchor" convention (`docs/dev/P4-SPLIT-MAP.md:69-70`) does not
  explain these; the range column is not consistently derived from the anchors.
- **N5. `tools/arch/deps.py` does not exist at this base.** The map cites it in the present tense as the
  layering lint (`docs/dev/P4-SPLIT-MAP.md:36`); the file is in neither the worktree nor any branch's history
  (`git log --all -- '**/deps.py'` empty). The map is faithful to its reference - `ref/ARCH-saguaro.md:55` also
  describes it as existing - but a P4 executor will not find the lint that is supposed to police reverse edges.
  Not the coder's error; noted so the manager can confirm the lint's landing job before P4 starts.

### Observations (for the manager, not defects of this change)

- **O1. The P3-source absence is real and honestly handled.** `plans/arch-next/p3/*/PLAN.md` is in neither this
  worktree nor any branch's history (verified: `git log --all -- 'plans/arch-next/p3/*/PLAN.md'` and
  `'**/SPEC-saguaro.md'` both empty; no `plans/` in HEAD's tree). `ref/P3-JOBS.md` is reconstructed from
  `ref/PLAN-migration.md` P3 items 1-14 + the P3 branch REPORTs (all verified in history: p3-broker-lib
  `5748104a16`, p3-claims-lib `1fdd4d426c`, p3-line-protocol `0f621709b9`, p3-vision-scale-server `1a30c84bd1`,
  the displace-policy/unloaded-wait merges) + commit messages, and the job names are cross-referenced in those
  sources (p3-grow-path "wave C" per `8dcecee632`; p3-foreign-pressure and p3-vision-loan-engine per
  `253f8341ea`; p3-delete-qe-refusals "wave F" per the unloaded-wait report; p3-delete-solo per item 13,
  `ref/PLAN-migration.md:202-204`). The report's open question 1 (`REPORT-p4-split-map.md:169-176`) asking the
  manager to confirm the job names and collision ranges against the real plans is the right escalation - but
  until F2 is fixed, P3-JOBS's job->region column must not be used.
- **O2. GPU work left to the manager: none owed by this change.** Analysis + a CPU-only Python tool; nothing
  built, no engine, no test binary, no `nvidia-smi` (the report's section 7, `REPORT-p4-split-map.md:160-165`,
  says the same and is true). The map's future P4 moves M1-M21 will need the card gates PLAN-migration P4 names
  (G0 per commit where flags are unchanged, else G1 + G3 per 3-4; Windows clang-cl; the Mac gated -
  `ref/PLAN-migration.md:221-224`); those belong to the P4 executor, not this prep job.

## Verification detail (each item the brief names)

- **Correctness (the deliverables' own claims, re-checked by hand).** The report's 16 anchor spot-checks
  (`REPORT-p4-split-map.md:152-156`) ALL hit their cited lines: main 3289, slot_fit 17740, slot_admit_fit
  18451, slot_grow_or_end 18582, copy_to_slot 18619, regroup 19482, pump 19558, persist_slot 19947,
  stage_prefill 20945, serve-loop `for(;;)` 24593, BSlot 16611, GpuStage 1954, StdinShared 15689, xcache 8648,
  kvg_ensure 10876, give_top 17342. Every state-struct range in section 4 re-verified exact EXCEPT GpuStage's
  end (N1): Options 684-1114, Turbo 1527-1531, Drive 1639, SplitDrive 1706, StageServe 1808, StagePools 1906,
  CheckpointPool 2573, StageThreads 2616, StdinShared 15689-15709, BSlot 16611-16665, bs 16666,
  slot_skip_live 16670, ss 5403, bslot_ss 7077, stages 5794, profile 5911, host_res 10312, heat 14816,
  pending 14831, astate 15313, aswaps 15314, xcache 8648, give_floor 17084, the globals g_turbo_res 1563 /
  g_turbo_ssd 1567 / g_turbo_skip_live 1574 / g_req_vram_free_mib 2204 / kVramSafeMib 2207 / g_last_h2d_gbps
  2856 / g_warm_thr 3023 / g_vl_slot_backed 3258, the includes at 58/64, the VLEND/VRECLAIM reader at
  15753-15766. Descriptive counts: 396 named lambdas reproducible (`scratch/p4/lambdas.txt`: 397 lines = header
  + 396, the method in `scratch/p4/lambdas.py` counts named lambdas from main() on); ~320 `getenv` = 322 lines;
  "204 flags" not reproducible by a distinct-`--token` count (221) but the counting method is undisclosed -
  descriptive, not load-bearing.
- **Feature OFF / byte-identical paths.** N/A - the diff changes no engine or behaviour code: 4 new files
  (`docs/dev/P4-SPLIT-MAP.md`, `tools/gen_region_map.py`, `tools/test_gen_region_map.py`,
  `REPORT-p4-split-map.md`; `git diff --stat`), `engines/qfn/src/program/generate.cpp` untouched (31,410 lines,
  unmodified), no runtime path exists to change.
- **Locks / threads / stdout interleaving.** N/A - no C++ changes; the tool is single-threaded, read-only, and
  prints one line per region (no interleaving surface).
- **Generated file.** `serve/qfn_engine.py` untouched (not in the diff); nothing was built, so
  `tools/saguaro/extract_qfn_engine.py` owes nothing - the report's claim (`REPORT-p4-split-map.md:24-25`) is
  verified.
- **Tests really exercise the change.** The plan's one named module, run once, one at a time:
  `tools.test_gen_region_map` - **Ran 24 tests, OK**. The tests pin the tool's contract on a hard-coded fixture
  with hand-written expected extents (find_definitions per kind incl. definition-vs-call-site; block_end
  nested/one-line/string-brace/comment-brace/struct/func/no-block; resolve lit-line-only/forward-decl/real-struct/
  func; manifest R01-R84 unique + known kinds) plus a real-file smoke (main/pump/slot_admit_fit/GpuStage/BSlot)
  and CLI cases (`--check` rc 0 with no MISSING on the real generate.cpp; `--region R57 --json`) - so the
  report's "--check rc 0, 0 MISSING" claim is exercised by the test run itself. No existing test file is touched
  by the diff: nothing went answered->refused, no assertion weakened (the brief's FIX-FIRST trigger: N/A). The
  map/report are documentation - not testable; their factual claims were re-verified by hand instead (above),
  which is how F1/N1/N3/N4 were found.
- **No paths outside the repo, no secrets.** The only absolute path in the diff is the permitted venv python in
  the report's test table (`REPORT-p4-split-map.md:150`); the tool's DEFAULT_FILE is repo-relative
  (`tools/gen_region_map.py:40-41`); no credential-like content in any added line (scanned). The report's
  worktree-containment claim (`REPORT-p4-split-map.md:192-195`) is consistent with what the tree shows
  (`scratch/p4/` holds the analysis scripts + the tool's sample output, untracked).
- **Commit hygiene.** Three commits, one per numbered step, named files only: `3272bf43a9` (the map alone),
  `b4d37245c0` (tool + test), `a7d79f0dce` (the report alone); no `git add -A`; zero
  Co-Authored-By/Claude-Session/Assisted-by lines in the range (the only grep hits are the house disclaimer
  sentences themselves, e.g. "no Co-Authored-By/Claude-Session/Assisted-by lines"); single author. `ref/`
  untracked as claimed (`git ls-files ref/` empty; shared exclude line 39 verified); the report force-added past
  the shared exclude's line 1595 (verified via `git check-ignore --no-index`), the house way.

## Plan conformance

Every numbered item of `PLAN-p4-split-map.md` (the plan names no PLAN-UPDATE or RCA; its required reading -
`ref/PLAN-migration.md` P4, `ref/ARCH-saguaro.md`, `ref/DECISIONS.md` - is checked as row 6):

| # | plan item | status |
|---|---|---|
| 1 | `docs/dev/P4-SPLIT-MAP.md`: every region of generate.cpp (line ranges at this base, function/block names) assigned to ONE target unit, with the state it reads/writes, cross-unit callers/callees, and the P3 job editing it now (from `plans/arch-next/p3/*/PLAN.md`, copied into ref/); moves ordered one reviewable unit each that builds and passes the suites alone; P3-region moves AFTER P3 lands | missing (partial) - committed `3272bf43a9`: 84 regions R01-R84 with the Unit/State/Callers/P3 columns, the move order (section 6; P3-collision moves last, Wave 4), the riskiest-5 preview; BUT 3,406 lines (10.8%, 17 gaps) are assigned to no region - incl. the whole Options struct 684-1124, in no region row and in no move's list (M1, `docs/dev/P4-SPLIT-MAP.md:303`) - while the coverage check claims "no gap" (`:279`), and `ref/P3-JOBS.md`'s job->region column contradicts the map's ids in all 7 rows (`ref/P3-JOBS.md:24-33`): F1, F2. The P3 source files are absent from the worktree AND history (verified) - the reconstruction is documented, source-noted and escalated (`REPORT-p4-split-map.md:169-176`), which is honest handling, not a deferral; the fix is in-worktree and scoped |
| 2 | `tools/gen_region_map.py` printing the current line ranges of the map's anchors + a unittest for it | done (`b4d37245c0`) - 24 tests OK (the plan's module, run once by this review); all 84 anchors resolve on the real file (`--check` rc 0, no MISSING, exercised by the test's CLI case); nit N2 (`--check --json` always exits 0) |
| 3 | A list of the explicit state structs P4 needs (name, fields, owner unit), shared mutable state first | done (`3272bf43a9`, map section 4) - 4.1 shared mutable first, 4.2 the file-scope globals, 4.3 the ARCH-3 seams; every range re-verified exact except GpuStage's end (N1) |
| 4 | `REPORT-p4-split-map.md`: the move order, the riskiest 5 regions and why | done (`a7d79f0dce`) - sections 4 (five, with reasons) + 5 (move order) + 6 (tests) + 8 (open questions); but it repeats the false no-gap claim (`:14`) and "31,411 lines" (`:40`) - F1/N3 |
| 5 | "No moves of engine code in this job" | done - the diff is 4 new files (map, tool, test, report); `engines/qfn/src/program/generate.cpp` and `serve/qfn_engine.py` untouched (`git diff --stat`) |
| 6 | The plan's required reading: `ref/PLAN-migration.md` section P4, `ref/ARCH-saguaro.md`, `ref/DECISIONS.md` | done - citations verified: P4 item 1 + exit (`ref/PLAN-migration.md:217-224`), P3 items 13/14 (`:202-206`), D-002/D-005/D-017/D-031 (`ref/DECISIONS.md:16`, `:19`, `:31`, `:45`), ARCH's unit table + leaves + downward dependency direction (`ref/ARCH-saguaro.md:40-56`); the map's sections 1-2 are faithful to them |

No item was left by the coder as a design call the plan required it to decide; the one unavoidable gap (the
absent P3 PLAN files) was reconstructed, disclosed and escalated (O1), which is the right handling. The
FIX-FIRST verdict rides on F1 (coverage - the plan's "every region" wording, with a false claim attached) and
F2 (P3-JOBS's reverse index), both small, in-worktree fixes.

Rules checked: none touched - the diff changes no engine/behaviour code (one doc, one CPU-only Python tool, its
test, the report), so no SPEC rule's behaviour is altered; `plans/arch-next/SPEC-saguaro.md` is not in this
worktree or its git history (verified: `git log --all -- '**/SPEC-saguaro.md'` empty), so the ids below are the
in-tree citations the map/report rely on and that this review re-verified: D-002, D-005, D-017, D-031
(`ref/DECISIONS.md`), ARCH 0's unit table + downward dependencies (`ref/ARCH-saguaro.md:40-56`), PLAN-migration
P3 items 13/14 + P4 (`ref/PLAN-migration.md:202-224`); plus VER-6/R24 (the review-lint contract this file is
written under, `tools/review_lint.py`).

---

Review process: read-only apart from this file; relative paths only (the one permitted absolute path:
`/opt/llm/saguaro/.venv/bin/python`); no `cd`, no `cd ..`, no `git stash`, no `pkill -f`/`pgrep -f`; no
sub-agents; no questions asked (unattended); the plan's one named test module run once
(`tools.test_gen_region_map`); nothing GPU touched (no build, no engine, no test binary, no `nvidia-smi`);
`git status` clean before and after apart from this file.