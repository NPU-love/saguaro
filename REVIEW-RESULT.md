VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT - p4-split-map, re-review after the FIX-FIRST round (read-only; this file is the only one written)

Review of `git diff 8136ddd99080d235aed6b12d7c31070089edbab7..HEAD` (branch `saguaro/q1-p4-split-map`, 12 commits:
the 3 job commits `3272bf43a9`/`b4d37245c0`/`a7d79f0dce`, the prior review's 2 `c39936c653`/`4fa5400284`, and the 7
fix commits `f0209f19a2`/`3109b13c12`/`79d43f5a09`/`fbc781a030`/`4e3e2bc26d`/`405a08a9c8`/`1924f51399`) against
`PLAN-p4-split-map.md` and `REPORT-p4-split-map.md`. The prior review was FIX-FIRST on F1 (coverage) + F2 (P3-JOBS
reverse index) + nits N1-N5; this pass re-verifies every fix independently and re-checks the whole diff against the
brief. All runs CPU-only: the plan's one named test module (`tools.test_gen_region_map`, run once - **Ran 26 tests,
OK**), read-only greps/seds against `engines/qfn/src/program/generate.cpp`, two read-only check scripts under
`scratch/` (`scratch/review_coverage.py`, `scratch/review_rev_index.py`), and git reads. No GPU: nothing built, no
engine, no test binary, no `nvidia-smi` - no GPU work is owed to the manager (O2).

## Verdict

**MERGE-WITH-NITS.** Every required plan item is done, and both FIX-FIRST findings of the prior round are genuinely
fixed - verified independently, not taken on trust:

- **F1 (coverage) - fixed.** My own parser of the 91 region rows (`scratch/review_coverage.py`) finds **0 gaps / 0
  uncovered lines over 1-31410**. `Options` now has region row R85 (684-1114; the struct's close at
  `generate.cpp:1114` verified) and is in move M1 (`docs/dev/P4-SPLIT-MAP.md:154`, `:315`). The two risk-zone
  leftovers are assigned (17601-17663 in R54, 17941-18020 in R56, `docs/dev/P4-SPLIT-MAP.md:226`, `:228`). The
  tool's MANIFEST and the test pin carry R85-R91; the report's false no-gap claim is corrected
  (`REPORT-p4-split-map.md:14`).
- **F2 (P3-JOBS reverse index) - fixed.** I derived the reverse index (job -> regions) from the map's section-5 P3
  column and compared it with `ref/P3-JOBS.md:28-37`: **all 7 jobs match** (grow-path 20 regions incl. R57,
  foreign-pressure R18/R20/R54/R75, vision-loan R47/R49/R56/R66/R69, line-protocol R05/R43/R47/R56/R67/R69/R72/R76,
  delete-solo R32/R70/R76/R77/R79/R80 + the disclosed R78 note, displace R76, unloaded-wait R26). My first run
  flagged R57; that was my own claim list omitting it - `ref/P3-JOBS.md:28` does cite R57.
- **N1-N4 - fixed** (detail under "Prior round" below). **N5** (tools/arch/deps.py absent) stays with the manager:
  it is not a plan item, the map's cite is faithful to `ref/ARCH-saguaro.md:55`, and writing the lint is P4 design
  work - leaving it is the right call, not a deferral of a required item.

The only new findings are nits: the map's Range column is not a partition in four places (N6 - pre-existing since
`3272bf43a9`, missed by both the prior review and the fix round because the coverage check tests gaps only), and
the carried observations. Nothing here breaks the plan's "every region ... assigned to ONE target unit" (each row
has a unit; every line is in at least one region), the anchors (all unique, all resolve), the P3 column (verified
consistent both ways), or the move order. The fixes are cosmetic trims of five range ends.

## Findings

### FIX-FIRST

None. No required plan item is absent or deferred by the coder (plan conformance below); no test went
answered->refused and no assertion was weakened (both tool files are new in this diff - verified absent at base
`8136ddd990` - and no other test file is touched).

### Nits

- **N6. The map's Range column is not a partition: four rows overlap others, and in three of those the same lines
  are claimed by DIFFERENT units.** All four are pre-existing (present in `3272bf43a9` unchanged except R14's
  start; the F1 fix extended R14 1639->1637 without trimming its end) and were missed because the coder's coverage
  check (`scratch/p4/gaps.py`) tests gaps only, never overlaps. Verified against the source and the tool's own
  brace extents:
  - **R20 (mem/) 2204-2266 vs R21 (obs/ + experts/) 2209-2387** (`docs/dev/P4-SPLIT-MAP.md:166-167`): R20's two
    anchors are `g_req_vram_free_mib` (`generate.cpp:2204`) and `kVramSafeMib` (`:2207`); `stall_report` starts at
    `:2209`. R20's stated end 2266 double-claims 58 lines of R21 (true end: 2208).
  - **R23 (exec/) 2616-3022 vs R24 (model/) 2690-2773 and R25 (platform/ + exec/) 2774-3078**
    (`docs/dev/P4-SPLIT-MAP.md:169-171`): `StageThreads` closes at `generate.cpp:2684` (the tool's extent is
    2616-2684); `load_control_vectors` is at `:2690`. R23's stated end 3022 double-claims 333 lines across two
    other units' regions (true end: ~2684-2689).
  - **R50 (serve/ + turbo/ + sched/) 16490-16708 vs R51 (conv/ + sched/) 16611-16670**
    (`docs/dev/P4-SPLIT-MAP.md:222-223`): R50's anchors are non-contiguous - `vram_command` (`generate.cpp:16490`)
    then `slot_turbo` (`:16672`) and `adm_first` (`:16693`) - with R51's `BSlot` (16611-16665, extent verified),
    `bs` (16666) and `slot_skip_live` (16670) wedged between. R50's single interval double-claims R51's 60 lines;
    the map's own region definition ("one contiguous block", `docs/dev/P4-SPLIT-MAP.md:66-67`) is violated.
  - **R14 (exec/) 1637-1806 contains R15 (exec/) 1651-1798** (`docs/dev/P4-SPLIT-MAP.md:160-161`): in the source
    the structs and the six `drive_*` free functions interleave (Drive 1639-1649, `drive_pool` 1651,
    `drive_pool_multi` 1681, SplitDrive 1706-1716, `drive_fold` 1720, `drive_sync` 1763, `drive_pool_stage` 1772,
    `drive_pool_split` 1774 - all extents from the tool), so neither row can be a clean interval. Same unit
    (exec/), so no cross-unit ambiguity - but **section 4.1's row (`docs/dev/P4-SPLIT-MAP.md:93`) states
    "Drive 1639-1705 / SplitDrive 1706-1806"; the actual extents are 1639-1649 and 1706-1716** - the stated ends
    swallow R15's functions.
  - Boundary artifacts of 1-3 lines each (R05/R06 458-460, R43/R44 14259-14260, R57/R58 18619-18620, R27/R28
    3850, R28/R29 5600, R49/R50 16490) are covered by the map's own caveat ("the end is exclusive-ish; re-anchor
    before trusting it", `docs/dev/P4-SPLIT-MAP.md:69-70`); likewise R91's start 9701 cuts into the router-copy
    loop that begins at `generate.cpp:9695-9697` (inside R33's range) while R91's anchor `SAGUARO_LOOKAHEAD_K`
    (9705) is correctly inside.
  - Why a nit, not FIX-FIRST: the plan's requirement is that every region is assigned to a target unit - true for
    all 91 rows; the coverage claim is about gaps - true (0); the anchors and the P3 column are unaffected; a P4
    executor keys moves by region id/anchor, and the tool re-anchors by anchor, not by range. Fix (cheap, do it
    before a P4 executor trusts the column): trim R20's end to 2208, R23's to 2684 (or 2689), re-cut R50 around
    R51 (two intervals or a note), trim R14's end to 1650 with a pointer to R15, correct 4.1's Drive/SplitDrive
    ends; and make the coverage check (`scratch/p4/gaps.py`) report overlaps too, so the next re-cut cannot
    repeat this.
- **N5 (carried from the prior round, unchanged). `tools/arch/deps.py` does not exist** - the map cites it in the
  present tense as the layering lint (`docs/dev/P4-SPLIT-MAP.md:36`); re-verified: `git log HEAD -- tools/arch/deps.py`
  is empty and there is no `tools/arch/`. The map is faithful to its reference (`ref/ARCH-saguaro.md:55` describes
  the same lint), the FIX-REPORT escalates it honestly (`FIX-REPORT.md:132-141`), and writing the lint is real P4
  design work - the manager decides where it lands (M1 or a pre-P4 commit). Not a plan item; does not gate the
  merge.

### Observations (for the manager)

- **O1. The P3-source absence is real and honestly handled (carried).** No `plans/` directory exists in the
  worktree; `ref/P3-JOBS.md` is a reconstruction, source-noted (`ref/P3-JOBS.md:5-15`) and escalated
  (`REPORT-p4-split-map.md:171-178`). With F2 fixed, its reverse index is now usable; the manager should still
  confirm the job names and collision ranges against the real plans when they surface.
- **O2. GPU work left to the manager: none.** Analysis + a CPU-only Python tool; nothing built, no engine, no test
  binary, no `nvidia-smi` (`REPORT-p4-split-map.md:162-167` says the same and is true). The G0/G1+G3 card gates
  belong to the future P4 move commits, which the map's section 6 already names per move.
- **O3. Descriptive counts.** "396 named lambdas" and "~320 getenv" (322) were re-verified reproducible by the
  prior round; "204 flags" still has no disclosed counting method (a distinct-`--token` count gives 221) - it is
  descriptive, not load-bearing, and no claim in the map or move order rests on it.

## Prior round's findings - re-verification

| Prior finding | Status | How I verified it this round |
|---|---|---|
| F1 coverage (17 gaps / 3,406 lines) | fixed (`f0209f19a2` + `3109b13c12`) | my own parser: 91 rows, 0 gaps over 1-31410 (`scratch/review_coverage.py`); R85 Options 684-1114 with the struct close verified at `generate.cpp:1114`; R85 in M1 (`docs/dev/P4-SPLIT-MAP.md:315`); risk-zone leftovers in R54/R56; MANIFEST + test pin carry R85-R91 (test run) |
| F2 P3-JOBS column | fixed in `ref/P3-JOBS.md` (uncommitted, house way - `ref/` excluded at shared exclude:39, re-verified via `git check-ignore`) | reverse index derived independently from the map's P3 column: all 7 jobs match (`scratch/review_rev_index.py`) |
| N1 GpuStage end | fixed (`79d43f5a09`) | struct closes at `generate.cpp:1977` (sed + tool extent 1954-1977); `ram_note` 1981-1984 now in R18 (1978-2042, `docs/dev/P4-SPLIT-MAP.md:163-164`) |
| N2 `--check --json` exit code | fixed (`fbc781a030`) | `missing` computed before the JSON branch and the exit-1 applies to both (`tools/gen_region_map.py:289-302`); two new tests (`tools/test_gen_region_map.py:204-231`) - exercised by my single test run (26 OK) |
| N3 "31,411" | fixed (`4e3e2bc26d`) | `wc -l` = 31,410; map `:6`/`:386` and report `:42`/`:185` now say 31,410; old commit messages left as history - correct, history is not rewritten |
| N4 four out-of-range cites | fixed (`405a08a9c8`) | `g_warm_thr`/`g_warm_join` 3023-3024 now cited under R25 (2774-3078 contains them; `PcieAuto` 3036 verified at `generate.cpp:3036`); `take` 5636 under R29 (5600-6072); `gdn_snapshot_bytes` 6073 under R30 (its first line); `ms` 22758 under R73 (22758-23601) |
| N5 deps.py absent | not fixed - manager decision | re-verified absent; faithful to `ref/ARCH-saguaro.md:55`; not a plan item (see N5 above) |

## Verification detail (each item the brief names)

- **Correctness.** The plan's one named module, run once, one at a time:
  `/opt/llm/saguaro/.venv/bin/python -m unittest tools.test_gen_region_map -v` -> **Ran 26 tests, OK**. The tests
  pin the tool's contract on a hard-coded fixture with hand-written extents (definition-vs-call-site per kind;
  brace matching through strings/comments; lit-line-only; forward-decl vs real struct; manifest R01-R91 unique +
  known kinds), plus a real-file smoke (main/pump/slot_admit_fit/GpuStage/BSlot) and CLI cases including both
  N2 exit-code paths - so the report's "26 tests OK" and "--check rc 0, 0 MISSING, all 91 anchors"
  (`REPORT-p4-split-map.md:151-152`) are exercised by the run itself. The report's 16 anchor spot-checks
  (`REPORT-p4-split-map.md:154-157`) ALL hit their cited lines (re-checked: main 3289, slot_fit 17740,
  slot_admit_fit 18451, slot_grow_or_end 18582, copy_to_slot 18619, regroup 19482, pump 19558, persist_slot
  19947, stage_prefill 20945, serve-loop `for(;;)` 24593, BSlot 16611, GpuStage 1954, StdinShared 15689, xcache
  8648, kvg_ensure 10876, give_top 17342). F1's new rows spot-checked at their boundaries: R86 6701 (ranking
  comment), R87 6825 (`---- CUDA0's session` marker), R31 7014 (`batch_groups_for`), R88 7801 (`d_logits` alloc),
  R89 7845 (`---- the CPU expert pool`; `node_of` 8392 inside), R90 8526 (`HostReliefScope`), R91 9705
  (`SAGUARO_LOOKAHEAD_K`).
- **Feature OFF / byte-identical paths.** N/A - the diff changes no engine or behaviour code: six files
  (`git diff --name-only`): `docs/dev/P4-SPLIT-MAP.md`, `tools/gen_region_map.py`, `tools/test_gen_region_map.py`
  (all new), `REPORT-p4-split-map.md`, `FIX-REPORT.md`, `REVIEW-RESULT.md`. `engines/qfn/src/program/generate.cpp`
  untouched (31,410 lines), no runtime path exists to change.
- **Locks / threads / stdout interleaving.** N/A - no C++ changes; the tool is single-threaded, read-only, one
  line per region.
- **Generated file.** `serve/qfn_engine.py` untouched (not in the diff); nothing was built, so
  `tools/saguaro/extract_qfn_engine.py` owes nothing - the report's claim (`REPORT-p4-split-map.md:26-27`) holds.
- **Tests really exercise the change.** Both tool files are new in this diff (verified absent at base
  `8136ddd990` via `git cat-file -e`); no pre-existing test file is touched, so nothing went answered->refused
  and no assertion was weakened (the brief's FIX-FIRST trigger: N/A). The map/report are documentation - not
  testable; their factual claims were re-verified by hand and by the two scratch parsers instead, which is how
  N6 was found.
- **No paths outside the repo, no secrets.** Scanned every added line in the range: the only absolute path is the
  permitted venv python in the report's test table (`REPORT-p4-split-map.md:150`); no credential-like content.
  `ref/` untracked as claimed (`git ls-files ref/` empty; `git check-ignore` shows `ref/` at shared exclude:39).
  My own runs stayed inside the worktree (the only gitdir contact was git's own exclude resolution via
  `git check-ignore`); scratch files under `scratch/` only.
- **Commit hygiene.** 12 commits, single author; each fix commit touches only the files it names (F1: map + report
  + tool + test; N1: map + report + tool comment; N2: tool + test + report; N3: map + report; N4: map; F1
  follow-up: map; FIX-REPORT: itself). No `git add -A` evidence (per-commit file lists are narrow); zero real
  Co-Authored-By/Claude-Session/Assisted-by lines - the only grep hits are the house disclaimer sentences
  themselves in commit bodies. `FIX-REPORT.md` force-added past the shared exclude (line 43 per its commit
  message), the house way.

## Plan conformance

Every numbered item of `PLAN-p4-split-map.md` (the plan names no PLAN-UPDATE or RCA as binding; its required
reading - `ref/PLAN-migration.md` P4 + P3 items, `ref/ARCH-saguaro.md`, `ref/DECISIONS.md` - is row 6):

| # | plan item | status |
|---|---|---|
| 1 | `docs/dev/P4-SPLIT-MAP.md`: every region of generate.cpp (ranges at this base, function/block names) assigned to ONE target unit, with state read/written, cross-unit callers/callees, and the P3 job editing it now (from `plans/arch-next/p3/*/PLAN.md`, copied into ref/); moves ordered one reviewable unit each that builds and passes the suites alone; P3-region moves AFTER P3 lands | done - `3272bf43a9`, coverage fixed `f0209f19a2` + `3109b13c12`: 91 regions R01-R91, independently parsed 0 gaps over 1-31410; Options has row R85 + move M1; risk-zone leftovers assigned; P3 column consistent and the ref/P3-JOBS.md reverse matches it in all 7 jobs; move order section 6 with P3-collision moves in Wave 4 last. Nit N6 (Range column ends; pre-existing) |
| 2 | `tools/gen_region_map.py` printing the current line ranges of the map's anchors + a unittest for it | done - `b4d37245c0`, N2 fixed `fbc781a030`: 26 tests OK (run once by this review); all 91 anchors resolve on the real file (`--check` rc 0, exercised by the test's CLI cases); `--check --json` exits 1 when any anchor does not resolve (`tools/gen_region_map.py:289-302`) |
| 3 | A list of the explicit state structs P4 needs (name, fields, owner unit), shared mutable state first | done - map section 4 (`3272bf43a9`, ends corrected `79d43f5a09` + `405a08a9c8`): 4.1 shared mutable first (Options/GpuStage/BSlot/... with owner + split columns), 4.2 file-scope globals, 4.3 the ARCH-3 seams; GpuStage 1954-1977 and Options 684-1114 re-verified against the source; nit N6 covers 4.1's Drive/SplitDrive ends |
| 4 | `REPORT-p4-split-map.md`: the move order, the riskiest 5 regions and why | done - `a7d79f0dce`, claims corrected `f0209f19a2` + `4e3e2bc26d`: section 4 (five riskiest with reasons), section 5 (move order), section 6 (tests: 26 OK, re-run by this review), section 8 (open questions incl. the P3-source escalation); the false no-gap claim at `:14` now states the re-verified 91-rows/0-gaps fact |
| 5 | "No moves of engine code in this job" | done - the diff is one doc, one CPU-only Python tool, its test, and the report/FIX-REPORT/review files; `engines/qfn/src/program/generate.cpp` and `serve/qfn_engine.py` untouched (`git diff --name-only`) |
| 6 | The plan's required reading: `ref/PLAN-migration.md` section P4 (+ the P3 items it names), `ref/ARCH-saguaro.md`, `ref/DECISIONS.md` | done - citations re-verified this round: D-002/D-005/D-017/D-031 (`ref/DECISIONS.md:16`, `:19`, `:31`, `:45`), PLAN-migration P3 item 13 (`:202-204`) + P4 = 1.4.1 (`:89`), ARCH's unit table + leaves + downward dependencies + the deps.py cite (`ref/ARCH-saguaro.md:42-56`); the map's sections 1-2 are faithful to them |

No item was left by the coder undecided: the one unavoidable gap (the absent P3 PLAN files) was reconstructed,
source-noted and escalated (O1), and N5 is a reference-file gap outside the plan's deliverables, escalated to the
manager with a landing proposal. The verdict is MERGE-WITH-NITS on the strength of N6's five range-end trims
(cosmetic, pre-existing) and the carried observations.

Rules checked: none touched - the diff changes no engine/behaviour code (one doc, one CPU-only Python tool, its
test, the reports), so no SPEC rule's behaviour is altered; `plans/arch-next/SPEC-saguaro.md` is not in this
worktree or its git history (verified: `git log HEAD -- plans/arch-next/SPEC-saguaro.md` empty, no `plans/` in
HEAD's tree), so the ids below are the in-tree citations the map/report rely on and that this review re-verified:
D-002, D-005, D-017, D-031 (`ref/DECISIONS.md:16`, `:19`, `:31`, `:45`), ARCH 0's unit table + downward
dependencies + the deps.py cite (`ref/ARCH-saguaro.md:42-56`), PLAN-migration P3 item 13 + P4
(`ref/PLAN-migration.md:89`, `:202-206`); plus VER-6/R24, the review-lint contract this file is written under
(`tools/review_lint.py`).

---

Review process: read-only apart from this file; relative paths only (the one permitted absolute path:
`/opt/llm/saguaro/.venv/bin/python`); no `cd`, no `cd ..`, no `git stash`, no `pkill -f`/`pgrep -f`; no
sub-agents; no questions asked (unattended); the plan's one named test module run once
(`tools.test_gen_region_map`); nothing GPU touched (no build, no engine, no test binary, no `nvidia-smi`);
scratch files under `scratch/` only (`review_coverage.py`, `review_rev_index.py`); `git status` clean before and
after apart from this file.