# FIX-REPORT - REVIEW-RESULT.md (p4-split-map), findings F1, F2, N1-N5

Branch `saguaro/q1-p4-split-map`, base `4fa5400284`. One commit per finding (F1 has a
follow-up). All work CPU-only: no CUDA/HIP binaries built or run, no engine, no
`nvidia-smi`, no GPU state touched. Every range/anchor claim re-verified against
`engines/qfn/src/program/generate.cpp` (31,410 lines) before the commit.

| Finding | Status | Commit |
|---|---|---|
| F1 coverage: 17 gaps / 3,406 uncovered lines | fixed | `f0209f19a2` + `3109b13c12` (follow-up) |
| F2 P3-JOBS collision column disagrees with the map | fixed in file, uncommitted (see below) | - |
| N1 GpuStage range / ram_note | fixed | `79d43f5a09` |
| N2 `--check --json` exit code | fixed | `fbc781a030` |
| N3 "31,411 lines" off by one | fixed | `4e3e2bc26d` |
| N4 anchors cited outside their region's range | fixed | `405a08a9c8` |
| N5 `tools/arch/deps.py` layering lint | not fixed - manager decision (see below) | - |

## F1 - the map's coverage claim was false (fixed)

The review found 17 gaps totalling 3,406 uncovered lines (10.8% of the file), including
the whole `Options` struct (684-1114) in no region row and no move. Fixed:

- **Added R85-R91** with anchors that resolve in `tools/gen_region_map.py`'s MANIFEST:
  R85 `Options` 684-1114 (config/ + app/ per section 4.1, added to move M1), R86
  post-split stage setup 6701-6824, R87 sessions' sizing 6825-7013, R88
  logits/head-alias/contexts 7801-7844, R89 CPU expert pool/arena/tier 7845-8525, R90
  host-relief/slot-storage/VRAM-report 8526-8647, R91 router-copy/lookahead/hit-path
  9701-9844.
- **Extended/re-cut 16 rows**: R03 255-267, R04 268-283, R09 1115-1165, R14 1637-1806,
  R32 7201-7800 (+sched/), R34 9845-10515 (+obs/), R35 10516-10857, R41 13101-13315,
  R42 13316-14101, R44 14259-14531, R45 14532-15092, R54 17341-17663, R55 17664-17940,
  R56 17941-18450, R73 22758-23601, R77 25386-26408 - each verified against the source
  at this base before committing.
- Moved the review's two "riskiest zone" leftovers into assigned regions: 17601-17668
  (give-guard loans) -> R54; 17941-18020 (cache give-back env_mib helper) -> R56.
- **Coverage check** (map section 5) now states the re-verified fact and names the
  re-cut rows; the report's false "no gap" claim (`REPORT-p4-split-map.md:14`) is
  corrected.
- Tool MANIFEST carries R85-R91; the test pin is `test_covers_regions_r01_to_r91`
  (`range(1, 92)`); report test table updated ("Ran 26 tests, OK", "all 91 anchors").
- **Note on the review's own enumeration**: its 16 listed gaps sum to 3,270, but its
  stated count/total (17 / 3,406) included gap 14401-14536, which its parser missed;
  this fix closes that gap too (R44 extended to 14531, R45 starts 14532).
- Follow-up `3109b13c12`: the coverage-check paragraph's list of re-cut rows omitted
  R35 (its start moved 10518 -> 10516), and 4.1's `Options` row now cross-references
  R85/M1 - review F1 point (a) was that Options had neither.

Verification: `python3 scratch/p4/gaps.py` -> "91 region rows / 0 gaps, 0 uncovered
lines"; `tools/gen_region_map.py --check` -> rc 0, 0 MISSING (91 anchors);
`scratch/p4/anchor_range_check.py` -> every region's primary MANIFEST anchor resolves
inside its stated range; `tools/review_lint.py` -> OK.

## F2 - P3-JOBS collision column (fixed in the file, uncommitted by design)

`ref/P3-JOBS.md`'s "regions P3 touched" column disagreed with the map's section-5 P3
column on all 7 job rows (e.g. delete-solo listed R50-R54, which do not exist as
delete-solo regions; the map says R32, R70, R76, R77-R80). Fixed in the file:

- Provenance note added above the table stating the column is the reverse of the map's
  section-5 P3 column and that the map is authoritative.
- All 7 rows rewritten as the reverse of the map's section-5 P3 column, verified
  programmatically (`scratch/p4/rev_index.py` derives the reverse index from the map
  and it matches the table): grow-path 20 regions, foreign-pressure
  R18/R20/R54/R75, vision-loan(-engine) R47/R49/R56/R66/R69, displace-policy R76
  (+admit R42/R74), line-protocol R05/R43/R47/R56/R67/R69/R72/R76, unloaded-wait R26.
  delete-solo follows the review's own fix wording ("solo path R77-R80", matching the
  map's section-5.I heading "The solo path (25386-27921)"); the row carries a note
  that the map's per-region column tags R78's anchor as grow-path's
  `slot_pregrow_start` even though R78's caller is the solo read - a strict
  per-region reverse derivation would omit R78, the section grouping keeps it.
  Plus R32 (solo fit helpers), R70 (refusal texts), R76 (BGEN->GEN dispatch),
  `give_floor` 17084 = R53/R54 state.
- The two stale "R50-R54" references (delete-solo row and the prose below it) are gone.

**Why uncommitted**: `ref/` is untracked by house design - shared
`.git/info/exclude:39` names `ref/`, `git ls-files ref/` is empty, and the map/report
say so. Committing `ref/P3-JOBS.md` would break that convention, so the fix lives in
the worktree file only. This is reported here rather than silently left.

## N1 - GpuStage range and ram_note (fixed)

GpuStage's range is 1954-1977 (the struct closes at 1977; the tool's brace extent
agrees), not 1954-1986. Lines 1978-1986 are a blank line, two comment lines and
`ram_note()` (1981-1984), which the old end swallowed into R17's model/+experts/+exec
attribution. `ram_note` is host-memory telemetry (it reads `HostMemoryReading`, the
type `MemSample` handles), so R18 now starts at 1978 and carries it - platform/, one
of the two the review allowed; beside the `MemSample` it reads was chosen. Fixed in
map 4.1 + R17/R18 rows + section 7, report sections 3 + 4.2, and the tool's MANIFEST
comment. Coverage re-verified after the change.

## N2 - `--check --json` exit code (fixed)

`gen_region_map.py --check` computed the missing-anchor count and exited 1 only in the
non-JSON branch, so a CI combining `--check --json` passed on missing anchors even
though the docstring presents `--check` as the CI re-check. The count is now computed
before the branch and applies to both output modes; the docstring says so. Two tests
added (`fbc781a030`), 24 -> 26, re-run once: **Ran 26 tests, OK**:
`test_check_json_ok_on_real_file` (rc 0 on the real file) and
`test_check_json_missing_anchor_exits_1` (rc 1 + stderr + valid JSON on a scratch/
fixture whose anchors are all missing, unlinked after the run). The report's test
table carries the new numbers.

## N3 - "31,411 lines" is off by one (fixed)

`generate.cpp` is 31,410 lines (31,410 newlines, trailing newline present; `wc -l` and
`grep -c ''` agree). Corrected in map `:6` and `:386`, report `:42` and `:185`, and
`ref/P3-JOBS.md:17` (untracked, so not committed - see F2). `main()`'s 3289-31410
(~28,122 lines) was already right. The step-1/step-3 **commit messages** also say
31,411; that is history and is not rewritten.

## N4 - anchors cited outside their region's range (fixed)

The four anchors the review named now sit inside their region's stated range:

- `ms` (22758): already fixed by F1's R73 extension (22758-23601).
- `g_warm_thr`/`g_warm_join` (3023-3024): were cited under R26 (3079-3288 - never
  contained 3023). Moved to R25 (2774-3078, which does contain them; R25's platform/
  covers the 4.2 owner), R26's state column drops "warm thread", and `PcieAuto`
  (3036, in R25's range) is cited too. Move M2 carries the warm-thread globals and
  notes the hipBLAS warm itself is gpu/'s (called from R89).
- `take` (5636): moved from R28 (3850-5600) to R29 (5600-6072, model/).
- `gdn_snapshot_bytes` (6073): moved from R29 (5600-6072) to R30 (6073-6700), the
  region whose first line it is.

No range changed, so coverage is unchanged (91 rows, 0 gaps re-verified); the tool's
MANIFEST representatives are untouched (`--check` rc 0). A scan of every region row's
anchor cell for out-of-range citations
(`scratch/p4/cite_scan.py`) finds only three intentional cross-references left
(R07's "613 is below" note - `pipe_dbg_env` at 613 is inside R08's range; R32's
"17795 lambda" pointer, inside R55; and the N1 prose), not mis-citations.

## N5 - `tools/arch/deps.py` layering lint (not fixed - manager decision)

The map cites `tools/arch/deps.py` as the layering lint that will police the P4 move
boundaries. That file does not exist in this worktree or in any branch's history
(`git log --all -- tools/arch/deps.py` is empty). Creating it is P4 work with a real
design surface (which edges are allowed, how the allow-list is expressed, what its
CI hook is), not a nit fix, and the review itself flags it as "manager to confirm the
lint's landing job before P4 starts". Left for the manager: decide whether the lint
lands as part of P4's first move commit (M1) or as a separate pre-P4 commit, and who
writes it.

## GPU work owed to the manager

None. This fix run is entirely CPU-only: no engine build, no test binary, no GPU
touched. The GPU gates (G0-G3) belong to the P4 move commits themselves, not to this
review-fix pass; the map's section 6 move table already names the gates each move
needs.

## Verification summary

- `python3 scratch/p4/gaps.py` -> 91 region rows, 0 gaps, 0 uncovered lines.
- `/opt/llm/saguaro/.venv/bin/python tools/gen_region_map.py --check` -> rc 0, 0
  MISSING, 91 anchors resolve.
- `python3 scratch/p4/anchor_range_check.py` -> every region's primary anchor is
  inside its stated range.
- `/opt/llm/saguaro/.venv/bin/python -m unittest tools.test_gen_region_map -v` ->
  Ran 26 tests, OK (run once, after the N2 test additions; no tool/test file changed
  after that run except map/report text).
- `/opt/llm/saguaro/.venv/bin/python tools/review_lint.py` -> OK.