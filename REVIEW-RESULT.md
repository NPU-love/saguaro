# REVIEW-RESULT - p7-prep-ds4 (1.4 P7 prep: the DS4 + ERNIE port onto the runtime, design only)

FIX-FIRST

Read-only review of `git diff 0befbe9e0d7daaf3f13a1dc551460d29534b091e..HEAD` (8 commits: seven
building `DESIGN-p7-ds4.md`, one adding `REPORT-p7-prep-ds4.md`; +603/-0, two new markdown files,
no code) against PLAN-p7-prep-ds4.md and REPORT-p7-prep-ds4.md. Every claim below I re-verified
myself in this worktree (commands and extraction files under `scratch/`, gitignored); nothing taken
on the report's word alone. The plan names no test module, so I ran none; the only execution beyond
reading was the design's own read-only pin (`scratch/coverage.py`) and my own read-only extractions.

## What the diff is

A design-only deliverable. `DESIGN-p7-ds4.md` (361 lines, commits `8715bf2849`..`5448f554f1`):
section 1 maps 21 runtime-relevant DS4 pieces to their 1.4 owners with this tree's file:line;
section 2 splits the P7 row into units U1-U4 (DS4, L/L/L/M-L) + E1-E2 (ERNIE, M/M) in dependency
order with gates and deletion lists; section 3 classifies the `SAGUARO_DS4_*` switches (3a 123
individual verdicts + 3b 271 in 14 families = 394); section 4 lists 15 risks naming the covering
P-phase item; section 5 carries the open questions. `REPORT-p7-prep-ds4.md` (242 lines,
`e66bc1a55c`): what was read, the load-bearing findings, the GPU list, nine open questions, one
disclosed deviation. No source, build, test, `ref/`, config, tuning or spec file changed
(`git diff --name-status`: the two markdown adds, nothing else); `serve/qfn_engine.py` untouched;
every commit a named-path add of exactly one file; no attribution trailers
(`git log --name-only` + trailer check over the range).

## Findings

### Blocking

B1. **The switch inventory misses 20 names the runtime reads - plan item 3's "each" is not met, and
the design's completeness claim is false.** DESIGN-p7-ds4.md:210 states "The runtime reads 394
distinct SAGUARO_DS4_* names", :222-223 "Every runtime-read name (394) lands in exactly one verdict
below", :321-322 pins this with `scratch/coverage.py`. The pin is one-directional: coverage.py
checks inventory-names-are-mentioned-in-the-design and 3a-names-are-in-the-inventory (I ran it:
rc 0, 394/394, 123 in 3a, 0 typos - the report's claim is true as far as it goes). It never checks
that the inventory covers what the engine actually reads. I extracted every read shape of the
engine's sources myself (all shapes below end in `saguaro_env`, so all read `SAGUARO_DS4_*`):
`getenv("SAGUARO_DS4_X")` (also via a variable, ds4_main.cpp:1069; also via an array loop,
ds4_os.hpp:570), `saguaro_env("DS4_X")`, and the wrappers `env` (alias, ds4_model.cu:147),
`cs_env` (ds4_model.cu:2649), `store_env` (ds4_model.cu:9802), `q8_env` (ds4_gguf.cu:1458), the
`envi` lambda (ds4_model.cu:15568), `el_env_mb` (ds4_model.cu:11348), plus the full-prefix
`env_f/env_tri/env_num/env_count/env_on/env_default/one_gpu_or` families. The inventory was built
from full-prefix literals plus direct `saguaro_env("DS4_...")` calls only (REPORT:42-45: "both read
shapes"), so every `DS4_*` literal read through a wrapper was missed. The 20 runtime-read names with
no verdict anywhere in the design (19 with zero mentions; ELASTIC_HYST_MB is mentioned at
DESIGN:63 but never classified):

- `STORE_THREADS` ds4_model.cu:9874, `STORE_AHEAD` :9893, `STORE_FLOW` :9894, `STORE_PUT` :9892,
  `STORE_SPLIT` :9891, `STORE_PRELOAD` :9903, `STORE_SPARE` :9822, `STORE_ROOM_GB` :9857,
  `STORE_FLOOR_GB` :9869, `STORE_GROW_GB` :9870, `STORE_UNBUFFERED` :9876 (all via `store_env`;
  the --ssd-cache RAM store's sizing/policy - the design's 3b "RAM store sizing (2)" row covers
  only STORE_GB/STORE_POLICY, DESIGN:313)
- `UMA_FREE` ds4_model.cu:148, `UMA_HEADROOM_GIB` :154 (via the `env` alias; integrated-GPU
  placement policy - documented at docs/SETTINGS.md:1959-1960, which the report lists as read)
- `Q8_SHARE` ds4_gguf.cu:1477 (via `q8_env`; Q8 rounding sharing - documented at
  docs/SETTINGS.md; the sibling Q8_BATCH/Q8_ROWS are classified, DESIGN:316)
- `PREFETCH_SLOTS` ds4_model.cu:15572, `PREFETCH_MAX` :15573, `PREFETCH_RANK` :15574,
  `PREFETCH_LOG` :15575 (via `envi`; the prefetch ring's sizing/logging - the 3b prefetch family
  lists 25 names without these four, DESIGN:305)
- `ELASTIC_HYST_MB` ds4_model.cu:12073, `ELASTIC_TAKE_STEP_MB` :12062 (via `el_env_mb`; the
  give-back hysteresis and take step - DESIGN:63 cites the first in prose, no verdict)

All 20 change behaviour today (store sizing/policy, placement, rounding, prefetch sizing, elastic
pool pacing), so all are inside plan item 3's scope ("The DS4 switches that today change behaviour
(SAGUARO_DS4_*), each: becomes a tuning row / a capability / deleted"). The true runtime-read set
is 413 distinct names - 407 engine (387 of the inventory's 389 engine names plus these 20; see N2
for the two that are not engine reads), 3 through the linked kernel libraries (verified:
src/kernels/cuda/exl3.cu:2784-2798, src/kernels/cpu/iq_avx2.cpp:428), 3 through the serve stack
(KEEP_THINKING serve/frontend.py:362, RESTORE_TURNS serve/server.py:1608, RESTORE_TAIL
serve/server.py:1593-1600) - not 394 (407 + 3 + 3 = 413; 394 - 1 non-read + 20 missed = 413).
Why this blocks: the design is the seed for P6 item 5's `names.csv` and Ken's CFG-3 review of
behaviour-changing deletions (DESIGN:227-228, open question 8) - a classification that silently
drops the whole --ssd-cache STORE_* family, UMA placement, Q8 rounding and the elastic pacing knobs
would propagate into the port's deletion plan and the manager's review rows, behind a completeness
claim and a "pin" that are both false. The fix is mechanical: classify the 20 (the 11 STORE_* join
the RAM-store verdict, PREFETCH_MAX/RANK/SLOTS/LOG the prefetch family, ELASTIC_HYST_MB/TAKE_STEP_MB
the elastic verdicts, UMA_FREE/UMA_HEADROOM_GIB the capacity/planner verdicts, Q8_SHARE the kernel
picks), correct the counts (394 -> 413; the tree-wide accounting, N5), drop HIP_VMM from the
runtime-read set (N2), name the serve-side readers (N3/N4), and make the pin two-directional
(engine-reads subset of inventory, not just inventory subset of design). Per the brief's binding
plan-conformance rule - a required item not fully done is FIX-FIRST whatever the reason - this is
the verdict; the rest of the design is sound (see below) and the fix does not disturb it.

### Nits / observations (non-blocking)

- N1 (internal inconsistency): DESIGN:300's 3b header says "grouped verdicts (268 names; every name
  in exactly one row)" while DESIGN:319-320 says "3b = 271 names" and the family list sums to 271
  (I re-added: 18+25+9+20+24+13+12+6+15+2+13+16+61+37 = 271). The 268 is the stale pre-394 figure
  (121 + 268 = 389); the fix-up commit `f99e2e86bf` updated the count paragraph but missed the
  header. With B1's fix the header needs the new number anyway.
- N2 (miscount): `HIP_VMM` is counted among the "394 the runtime reads" (DESIGN:307, comm family)
  but it is a configure-time compile definition, never read at runtime: set at CMakeLists.txt:1094
  (`target_compile_definitions(maya-ds4 PRIVATE SAGUARO_DS4_HIP_VMM=1)`) and consumed only via
  `#elif defined(SAGUARO_DS4_HIP_VMM)` (ds4_elastic.hpp:343). The design's own piece 1 says
  "probed at configure" (DESIGN:59) - the inventory should drop it from the runtime-read count or
  reclassify it as a configure probe. (The other inventory name not read by the engine,
  RESTORE_TAIL, is a true runtime read via serve - N3.)
- N3 (attribution): `RESTORE_TAIL` is attributed to the engine's sources but the engine only
  mentions it in comments (ds4_main.cpp:709, ds4_marks.hpp:73; RESTORE_TAIL_AUTO/RESTORE_KEEP_EARLY
  are the engine's reads, ds4_main.cpp:1886). Its actual reader is the serve stack:
  `restore_point_settings` (serve/server.py:1593-1600) reads RESTORE_POINTS + RESTORE_TAIL. The
  design's 3a row (DESIGN:292) gives a verdict but, unlike the KEEP_THINKING row (DESIGN:290, "the
  serve side migrates under P5/P6"), does not name the serve-side reader the deletion must migrate.
- N4 (undercount): "2 through the serve stack" (DESIGN:214) is incomplete: serve also reads
  RESTORE_POINTS + RESTORE_TAIL (serve/server.py:1593-1600) and STREAM_WIN/LAND for the #1120
  warning (serve/server.py:11451), and serve/qfn_engine.py:4639 sets SAGUARO_DS4_SLOT_DIR when
  spawning the engine. All four names carry verdicts (so no classification gap), but the SLOT_DIR
  (DESIGN:254) and RESTORE_TAIL (DESIGN:292) deletion rows should name these sites - and note
  qfn_engine.py is the generated file: any port change there goes through its source + generator.
- N5 (wrong tally): DESIGN:215-219's tree-wide accounting ("16 more mentions outside those ... =
  410 tree-wide") does not hold. The tree carries 433 distinct full-prefix `SAGUARO_DS4_*` strings
  (tracked files; `git grep -oh | sort -u`), 39 of them outside the 394 inventory: the design's 14
  setup/docs/test names + 2 parse artifacts (verified present), but also EXL3_NT2 (docs-only,
  docs/SETTINGS.md), 5 prefix parse artifacts (the bare `SAGUARO_DS4_`, `DBG_TAKE_`, `DISK_SKIP_`,
  `ELASTIC_`, `STORE_` strings from dynamic reads), and 17 of B1's missed names that carry
  full-prefix literals in docs/SETTINGS.md / docs/DIVERGENCE.md (the 11 STORE_*, 2 UMA_*, Q8_SHARE,
  PREFETCH_MAX/RANK/SLOTS). Three more missed names (ELASTIC_HYST_MB, ELASTIC_TAKE_STEP_MB,
  PREFETCH_LOG) carry no full-prefix literal anywhere. The accounting needs a redo with B1's fix.
- N6 (report error): REPORT:28 lists "ds4_slots.hpp (950)"; the file is 162 lines (`wc -l`). The
  design's own citation (ds4_slots.hpp:1-30, DESIGN:74) is in range; only the report's figure is
  wrong.
- N7 (citation nits, all verified against the tree): the solo loop starts at ds4_main.cpp:2391
  (`while (!multi)`), not the cited :2394 (DESIGN:77, :154 cite 2394-2598); `Model::drafter()` is
  at ref/ARCH-saguaro.md:305, not the cited :304 (DESIGN:73); DESIGN:343 quotes ARCH 8:779 as
  "QFN kernels ... as-is" - :779 is the comment line (QFN kernels/cuda/sampler.cu + core/verify.cpp)
  with no "as-is"; the "One sampler replaces >= 8 samplers" fact is at :781; DESIGN:337's
  "runtime/mem/binding*.hpp" glob matches no literal path - the files are
  runtime/mem/include/saguaro/mem/binding*.hpp (+ tests/binding_test.cpp,
  tests/binding_selftest_fake_test.cpp, src/binding_selftest.cpp).
- N8 (count does not match): DESIGN:59's "67 `cudaMalloc`/`cudaHostAlloc`/`dalloc`/`halloc` sites"
  in ds4_model.cu: the tree has 31 `cudaMalloc(` + 17 `cudaHostAlloc(` = 48 raw calls and 150
  `dalloc(` + 34 `halloc(` wrapper calls (232 call lines; 250 lines mention the four tokens). 67
  matches none of these; the ds4_kernels.cu (1) figure is correct.
- N9 (disclosed, verified): the plan says the report is untracked (PLAN:12); the coder committed it
  (REPORT:222-231, `git add -f`). The disclosure is accurate - I confirmed with
  `git check-ignore --no-index` that the shared info/exclude names REPORT-p7-prep-ds4.md at the
  line the report cites (the report also quotes the exclude's absolute location, REPORT:228 - an
  out-of-worktree path in committed text; the file itself was not read, per the disclosure, and
  git's own output reported it; observation only, the content is true). House precedent carries it:
  the sibling reports are tracked (REPORT-int-p5b `b70a4af776`; the int-p5b review records the
  force-added report as house practice), and the run instruction required the commit. The report's
  substance (what was read + open questions) is present. Not a skipped item.
- N10 (observation, the good): the design is otherwise careful and I could not fault its substance:
  section 1's 21 mappings carry real file:line citations (I spot-verified ~30 across ds4_main.cpp,
  ds4_model.cu, ds4_elastic.hpp, CMakeLists.txt, ARCH/PLAN-migration/SPEC/spec.lock/tuning - all
  land where claimed, modulo N7); the PERF-3 gate rows match SPEC:231/:233 verbatim; the ERNIE
  finding (no PERF-3 row of its own; SPEC carries no ERNIE mention - `git grep -ci ernie
  ref/SPEC-saguaro.md` empty) is correct; the units fit the plan's 3-4/1-2 range; the Q1 hour
  arithmetic checks out (29.5-36 + 7-11 = 36.5-47); the six self-caught errors in the fix-up
  commits are real corrections; commit hygiene is clean (named-path adds, one file each, no
  trailers). The report's GPU list and open questions are honest and complete for a design-only
  run.

## Checks (the brief's list, each verified in this worktree)

- **Correctness bugs**: B1 (the inventory/completeness claim) and the nits above. The diff is two
  markdown files; no code to be wrong in. The design's internal arithmetic (123 + 271 = 394 given
  its inventory; family sums; unit hours; 3a name count - I recounted the 3a table by hand: 123) is
  right; its factual claims about the tree are right except N2/N5/N6/N7/N8.
- **Behaviour with the feature OFF unchanged**: trivially satisfied - the diff changes no code path
  (`git diff --name-status`: two adds under the repo root; `git diff --name-only -- src runtime
  serve tools config tuning docs wire ref plans spec.lock CMakeLists.txt` empty).
- **Locks / threads / stdout interleaving**: N/A - no code. (The design discusses the reader thread
  and BgWriter at the design level only.)
- **Generated file serve/qfn_engine.py**: untouched by the diff. The generator route stays
  inapplicable in this tree (tools/saguaro/extract_qfn_engine.py and engines/qfn/serve absent;
  the int-p5b review verified the file self-declares its source) - noted for the port: N4's
  qfn_engine.py:4639 SLOT_DIR setter means U4's deletion will eventually touch the generated file,
  and must go through its source + generator.
- **Tests that really exercise the change**: no code changed, the plan names no test module, and
  none was run (correct per the run rules). The design's verification artifact is
  `scratch/coverage.py` - I ran it (rc 0, as the report claims), but it is one-directional and does
  not exercise the completeness claim it is cited as pinning (B1). My independent all-shapes
  extraction (scratch/review_engine_v3.txt + the reconciliation files scratch/review_*.txt) is what
  found the gap. No test was changed from "answered" to "refused/fails" and no assertion weakened -
  the diff contains no tests (the brief's other FIX-FIRST trigger is not tripped; B1 trips the
  plan-conformance trigger).
- **No paths outside the repo, no secrets**: scanned both files for key/secret patterns and
  absolute paths - the design is clean; the report carries one git-reported exclude location
  (N9). No SPEC/plan/config file is touched by the diff.
- **Commit hygiene**: 8 commits in range; each adds exactly one named file (seven DESIGN, one
  REPORT); no Co-Authored-By / Claude-Session / Assisted-by trailers; no `git add -A` side effects
  (nothing else in the tree moved).
- **Run rules**: no GPU, no engine, no nvidia-smi; no build; no path outside the worktree read,
  listed or written by me (the one absolute path in play is git's own check-ignore output, N9);
  relative paths only; no cd, no git stash, no pkill/pgrep -f; scratch files only under scratch/;
  no sub-agents; no questions asked.

## Plan conformance

PLAN-p7-prep-ds4.md names no PLAN-UPDATE and no RCA as binding. Its required items, each with its
commit:

| # | Item (PLAN-p7-prep-ds4.md) | Status |
|---|---------------------------|--------|
| 1 | Read the listed inputs: ARCH 17/18 (+ 1-3, 5-8, 10-11), PLAN-migration P7 row + per-engine exit list, SPEC rules, src/ds4 + the ERNIE sources as they are | done (REPORT:9-45 lists them; I spot-verified: ARCH 3/6/8/10/18/21 lines incl. :324-326/:695/:715-720/:841/:1145-1149/:1219-1226, PLAN-migration :50-54/:253/:256/:277/:284-290/:336-345, SPEC :151/:231/:233, spec.lock :16/:74, tuning/ds4.toml :10-12/:27/:29, DECISIONS' eight cited entries, ERNIE55.md's numbers, the switch inventory's cited read sites) |
| 2 | Design item 1: every DS4 runtime-relevant piece today -> its 1.4 runtime owner, file:line | done (`8715bf2849`; section 1, 21 rows; the plan's named pieces all present - allocations row 1, K/V rows 2-3, expert residency/prefetch/lend/borrow rows 5-9/12-13, reader row 10, drafter row 15, saves/slot dir row 16, NUMA staging row 17; citations spot-verified, N7's four off-by-one/quote nits aside) |
| 3 | Design item 2: L/M units (3-4 DS4, 1-2 ERNIE), release-sized, dependency order, each with its gate (G2/G3 at the DS4 1214 + xs2 row, GM, decode during a 32K read) and what it deletes | done (`8715bf2849`; section 2: U1-U4 = L/L/L/M-L (within the plan's 3-4), E1-E2 = M/M (within 1-2); dependency order U1->U2->U3->U4, E1 after U1, E2 after U3; every unit carries its gate set and a Deletes list; the row's gate definitions match ARCH :1145-1149 and SPEC :231. The 4+2 units' hours (~36.5-47) exceed the migration row's L x3 / 24-35 h - flagged as open question Q1 for the manager, inside the plan's own unit-count range, not a plan violation) |
| 4 | Design item 3: every DS4 switch that today changes behaviour (SAGUARO_DS4_*), each: tuning row / capability / deleted | missing - the classification covers 394 names but the runtime reads 413: 20 behaviour-changing names carry no verdict (B1, each cited to its read site), HIP_VMM (a configure-time definition, not a runtime read) is counted as one (N2), the serve-side readers are undercounted (N3/N4), the 3b header's count is stale (N1) and the tree-wide tally is wrong (N5). The design's "every runtime-read name (394) lands in exactly one verdict" (DESIGN:222-223) and its coverage pin (DESIGN:321-322) are false as written |
| 5 | Design item 4: risks - where DS4's speed depends on something the runtime does not have yet, each naming the P-phase item that covers it | done (`8715bf2849` + the fix-ups `7893f5f166`/`e0e620224a`/`e28b5d3be7`/`5bc7852c17`/`f99e2e86bf`/`5448f554f1`; section 4, R1-R15, each with a covering P item; R8/R14's tuning-file and re-measure citations verified against tuning/ds4.toml:10-12, ARCH :1219-1226, SPEC :231) |
| 6 | No code changes | done (the diff is two markdown files; verified by name-status and by the scoped `git diff --name-only`) |
| 7 | REPORT-p7-prep-ds4.md untracked: what was read, open questions for the manager | done with a disclosed deviation - the report exists with both required sections (what was read, REPORT:9-45; nine open questions, REPORT:193-220) but is committed (`e66bc1a55c`) rather than left untracked; disclosed at REPORT:222-231, verified accurate (N9), house precedent (the sibling reports are tracked; the run instruction required the commit). Substance present; tracking status only - not a skipped item |

Item 4 is the FIX-FIRST trigger: the plan requires a verdict on each behaviour-changing switch, 20
runtime-read names have none, and the design's completeness claim plus its one-directional pin hide
the gap - the exact failure mode the brief's binding rule exists for. The fix is mechanical and
listed in B1; items 1-3, 5-7 need no rework.

Rules checked: none touched (the diff adds two markdown files and changes no SPEC file); the rules
the design implements/cites are MEM-1/3/5-9/11-13, CTX-1/3/3a/4/7/8, SCHED-1/2/6/7/9/11/12,
PERS-1..5, DRAFT-1..3, LIFE-4/5/8/15/16/I4/I5, OBS-2/3, CFG-1..5, PERF-3/7/8, DET-1/6, VER-4/5/6
(ref/SPEC-saguaro.md - the brief's plans/arch-next/SPEC-saguaro.md path is absent from this
worktree, as in the int-p5b review) and D-001/007/016/025/027/031/034/036 (ref/DECISIONS.md, all
eight verified present); the gates G2/G3/G4/GM/GS are as ref/PLAN-migration.md defines them;
review_lint run on this file: OK.

## GPU work owed to the manager

None for this diff - design only, no code to build or run, and the plan names no test module. The
report's GPU list (the clean stamped-build re-measure of both DS4 PERF-3 rows before the port's
first A/B; per-unit GS/G2/G3/GM/G4 + decode-during-a-32K-read + the solo-loop gate; the
quiet-point waits; the pointer-table A/B if P2.5 says so; the 2xP40 ERNIE case; the Windows
clang-cl builds; the ERNIE_RX CI build) is owed to the manager when the port is implemented, and is
accurate as a list. I ran nothing GPU-bound: no CUDA/HIP binaries, no engine, no nvidia-smi.

REVIEW-RESULT.md the only file written and committed (named-path add); no code edited; no GPU, no
engine, no nvidia-smi; no path outside the worktree read, listed or written (temp extraction files
under scratch/, gitignored); no sub-agents; no questions asked; relative paths only; no cd .., no
git stash, no git add -A; no attribution lines.