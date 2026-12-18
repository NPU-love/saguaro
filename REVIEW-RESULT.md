# REVIEW-RESULT - p7-prep-ds4 (1.4 P7 prep: the DS4 + ERNIE port onto the runtime, design only) - round 2

MERGE-WITH-NITS

Read-only review of `git diff 0befbe9e0d7daaf3f13a1dc551460d29534b091e..HEAD` (13 commits: the nine
design-only commits building `DESIGN-p7-ds4.md`, the report `REPORT-p7-prep-ds4.md`, the previous
review `REVIEW-RESULT.md` (FIX-FIRST), and the four fix-round commits `74eaf8d154`/`d7f1432121`/
`8aaf2a1c21`/`727082534e` carrying `FIX-REPORT.md` and the B1/N1-N8 fixes) against
PLAN-p7-prep-ds4.md and REPORT-p7-prep-ds4.md. This is the round after the previous review's FIX-FIRST
(B1: the switch inventory missed 20 runtime-read names). I re-verified every fix independently in this
worktree (my extractions under `scratch/rev2_*`, gitignored); nothing taken on the report's or
FIX-REPORT's word alone. The plan names no test module, so I ran none; the only execution beyond
reading was the design's own read-only pin (`scratch/coverage.py`) and my own read-only extractions.

## Verdict

The previous round's blocking finding B1 is fixed and verified: the inventory is complete (my
independent all-shapes extraction reproduces its 410 engine reads exactly), every one of the 417
inventory names carries exactly one verdict, and the pin is now genuinely two-directional. N1-N8 are
fixed and verified at their cited lines. Two new nits (the qfn_engine.py "generated" claim, one
citation range off by a line) - both non-blocking, no code in the diff, no plan item missing. The
previous round's other FIX-FIRST trigger is not tripped: the diff contains no tests, none changed
from "answered" to "refused/fails", no assertion weakened.

## What the diff is

Design-only deliverable plus its fix round. `git diff --name-status`: four files - `DESIGN-p7-ds4.md`
(384 lines, new), `REPORT-p7-prep-ds4.md` (276, new), `FIX-REPORT.md` (212, new), `REVIEW-RESULT.md`
(the previous round's review, committed by `b7a6f78dc9`; the four fix-round commits touch only the
three deliverable files). `git diff-tree` per commit: each commit adds/modifies exactly one named
file. No source, build, test, `ref/`, config, tuning or spec file changed;
`serve/qfn_engine.py` untouched; no `Co-Authored-By`/`Claude-Session`/`Assisted-by` trailers
(`git log --format='%b'` over the range: empty).

## Verification of the previous round's fixes (each re-run by me, not read off FIX-REPORT.md)

- **B1 (the inventory missed 20 runtime-read names) - fixed, verified.** I wrote my own all-shapes
  extractor (`scratch/rev2_extract2.py`): every string literal passed to every env-reading shape in
  `src/ds4` - `saguaro_env`/`getenv` literals (full-prefix and `DS4_`-short), the wrappers `cs_env`
  (prepends `DS4_`, ds4_model.cu:2649-2651), `store_env` (:9802-9803), `q8_env` (ds4_gguf.cu:1458-1459),
  the `envi`/`el_env_mb` lambdas (:15568-15569, :11348-11349), the `env_f`/`env_tri`/`env_num`/
  `env_count`/`env_on`/`one_gpu_or` families (:2396, :3279-3280, :6360, :10299-10300, ds4_main.cpp:1057,
  :2716-2720), plus the `env` alias (`const auto env = saguaro_env`, ds4_model.cu:147 - its only two
  reads `DS4_UMA_FREE`/`DS4_UMA_HEADROOM_GIB` at :148/:154, and I confirmed no other `env("DS4_` site
  exists), plus the three dynamic shapes (SLOT_RAM_GB via variable ds4_main.cpp:1069; NO_HUGEPAGES in
  an array loop ds4_os.hpp:570-571; the helper Knob loop `saguaro_env(k.name)` ds4_model.cu:17558 over
  the Knob table :17554-17557, guarded :17497-17499, `helper_parse` called :4523). Result: **410
  engine reads - exactly the coder's `scratch/engine_reads_all.txt`** (my set minus the two `env`-alias
  names; `comm` shows the difference is precisely those two). I also checked every non-literal
  `saguaro_env`/`getenv` site in src/ds4: the arch-defaults table (`ds4_arch_defaults.cpp:82-83/100-101`,
  `getenv(kv.first)`) iterates an empty table today (its only reads are the literal off-switches
  SM61/SM75/GFX12_DEFAULTS, all inventoried), and the `on(k)` lambda at ds4_model.cu:18476-18478 iterates
  literals already inventoried (DS4_HELPER, DS4_TP_GGUF_UNEVEN) - so there is no fourth dynamic shape
  and the design's "three dynamic shapes" claim (DESIGN:215-217) holds. The 417 inventory
  (`scratch/ds4_switches_all.txt`) = 410 engine + 3 kernel-library (EXL3_MV1 exl3.cu:2799, EXL3_NT
  exl3.cu:2784-2785, IQ1M_PDEP iq_avx2.cpp:428 - all verified reads, links CMakeLists.txt:1042) + 3
  serve (KEEP_THINKING frontend.py:359-362, RESTORE_TURNS server.py:1605-1608, RESTORE_TAIL
  server.py:1593-1601 - verified) + HIP_VMM (configure-time, see N2 below). All 23 previously-missed
  names now carry verdicts: the 11 STORE_* in the 3b store row (13 names, DESIGN:334), PREFETCH_
  SLOTS/MAX/RANK/LOG + the HELPER_RECENT trio in the prefetch family (32 names, DESIGN:326), Q8_SHARE
  in the kernel row (62 names, DESIGN:337), ELASTIC_HYST_MB/TAKE_STEP_MB as new 3a rows
  (DESIGN:260-261), UMA_FREE/UMA_HEADROOM_GIB in the APU/COMMIT_CAP row (DESIGN:285). The pin
  (`scratch/coverage.py`, which I read in full - it re-derives the engine set, checks engine-reads
  subset of inventory, inventory names in the design, 3a names are inventory names, 3a/3b disjoint
  with union = inventory exactly) runs **rc 0**. My own independent recount of the design's tables:
  **3a = 127, 3b = 290, union = 417, unclassified = 0**; the family sum checks by hand (18+32+9+20+24
  +13+12+6+15+13+13+16+62+37 = 290). The knob-trio disclosure (FIX-REPORT:49-58: the review's own
  extraction also missed them, 407 -> 410) is accurate - I reproduced it.
- **N1 (stale 3b header) - fixed.** DESIGN:321 now says 290, matching the family sum.
- **N2 (HIP_VMM miscounted) - fixed.** DESIGN:223-225 reclassifies it: configure-time compile
  definition (CMakeLists.txt:1094 `target_compile_definitions(maya-ds4 PRIVATE SAGUARO_DS4_HIP_VMM=1)`,
  verified) consumed only via `#elif defined` (ds4_elastic.hpp:343, verified; `git grep` finds no
  runtime read - only the comment at ds4_elastic.hpp:7). It keeps its comm-row verdict (DESIGN:328).
  416 runtime-read + HIP_VMM = 417, consistent everywhere.
- **N3 (RESTORE_TAIL attribution) - fixed.** DESIGN:221-222 and the 3a row (DESIGN:313) reattribute it
  to the serve stack; verified: the engine mentions it only in comments (ds4_main.cpp:709,
  ds4_marks.hpp:73 - both verified comment lines), the reader is `restore_point_settings`
  (server.py:1593-1601, the reads on :1601, verified). RESTORE_TAIL_AUTO/RESTORE_KEEP_EARLY remain
  engine reads (in the 410).
- **N4 (serve touchpoints undercounted) - fixed.** DESIGN:236-240 names them all, each verified:
  RESTORE_POINTS/RESTORE_TAIL reader (server.py:1593-1601) + the SERVER_ENV list (:11424), STREAM_WIN/
  LAND for the #1120 warning (server.py:11446-11457), the qfn_engine.py SLOT_KEEP/SLOT_GB/SLOT_DIR
  setter (:4635-4639, verified). The SLOT_DIR/RESTORE_POINTS/RESTORE_TAIL 3a rows carry the notes
  (DESIGN:275, :310, :313). (The "generated" framing of qfn_engine.py is wrong - see finding N1
  below.)
- **N5 (tree-wide tally) - fixed, verified exactly.** My redo: `git grep -ohE 'SAGUARO_DS4_[A-Z0-9_]+'`
  over tracked files = **432 distinct** (DESIGN:225-226); **18 outside** the inventory - precisely the
  18 the design lists (DRAFTER, BENCH_EXPERTS, BENCH_TOKENS, ATTN_TEST_EXTREME, PARK_GB, IQ2V, IQ3V,
  IQ4V, IQ_Q4X, Q4XV, IQ_TC_RM, EXL3_NT2 = 12; the parse artifacts DBG_TAKE_, DISK_SKIP_, ELASTIC_,
  RESIDENT_, STORE_, X = 6); 432 - 18 = **414 of the inventory**, and the 3 inventory names absent
  from the tree grep are exactly ELASTIC_HYST_MB/ELASTIC_TAKE_STEP_MB/PREFETCH_LOG (wrapper-only short
  forms, as DESIGN:227-228 says). The FIX-REPORT's reconciliation with the previous round's 433/39
  ("39 - 17 - 3 - 1 = 18", FIX-REPORT:116-117) checks out arithmetically.
- **N6 (report's ds4_slots.hpp figure) - fixed.** REPORT:26 now says 162; `wc -l` = 162. The other
  figures on the same line re-verified: ds4_main.cpp 6,015, ds4_model.cu 29,816, ds4_elastic.hpp 833,
  tuning/ds4.toml 631 - all correct.
- **N7 (citation nits) - fixed, all four verified.** Solo loop `while (!multi)` opens ds4_main.cpp:2391,
  closes :2589, :2590 starts the multi comment - the design's 2391-2589 (DESIGN:77, :154) and the
  report's Q7 (REPORT:226) now correct. `Model::drafter()` is ref/ARCH-saguaro.md:305 (:304 is the
  decode pure virtual) - DESIGN:73 correct. The binding glob is runtime/mem/include/saguaro/mem/
  binding*.hpp - the three files exist (binding.hpp, binding_selftest.hpp, binding_selftest_core.hpp);
  DESIGN:360 correct. ARCH 8: the quote "One sampler replaces >= 8 samplers (A9 2.6)" is at :781, the
  comment naming QFN kernels/cuda/sampler.cu + core/verify.cpp at :779, the "as-is" at :774 about
  spec/controller.hpp - DESIGN:366 (R10) now quotes :781 and describes :779 correctly.
- **N8 (piece 1's "67 sites") - fixed, verified exactly.** DESIGN:59 now says 48 raw call lines
  (31 `cudaMalloc(` + 17 `cudaHostAlloc(`) and 184 wrapper call lines (150 `dalloc(` + 34 `halloc(`)
  in ds4_model.cu - `grep -cF` per token over the file gives 31/17/150/34 exactly - and ds4_kernels.cu
  (1), which is its single `cudaHostAlloc(` line.
- **N9/N10 - no action needed, as the review said.** The tracking deviation's disclosure (REPORT:256-
  265) remains accurate: `git check-ignore --no-index` reports the shared exclude naming
  REPORT-p7-prep-ds4.md (:1763), FIX-REPORT.md (:43) and REVIEW-RESULT.md (:42); DESIGN-p7-ds4.md is
  not ignored and was added normally. House precedent carries it (the sibling reports are tracked);
  the substance (what was read, open questions) is present.

## Findings (this round)

### Nits (non-blocking)

- N1 (factual error in the design, in three places): the design claims `serve/qfn_engine.py` "is
  generated, so a port change there goes through its source + the generator" (DESIGN:239-240) and the
  SLOT_DIR row repeats it (DESIGN:275: "that file is generated, so the deletion migrates the setter
  through its source + the generator (the house rule)"); the report echoes it (REPORT:249). In this
  tree the file **is the source**: its own header says "This file is the source: edit it directly"
  (serve/qfn_engine.py:3), docs/FEATURES.md:41 ("serve/qfn_engine.py, which is the source: a driver
  feature is made there directly"), and docs/DIVERGENCE.md:670-671 ("hand-maintained; the generator
  and engines/qfn/serve are gone") and :719-720 ("(removed) tools/saguaro/extract_qfn_engine.py ...
  serve/qfn_engine.py is now the source and that server and the generator are deleted"). The design's
  own parenthetical concedes "neither the generator nor engines/qfn/serve is in this tree" (verified:
  both paths absent), and FIX-REPORT.md:101 even says "the file self-declares its source" - yet the
  leading claim stays "generated". Why it matters: U4 deletes SLOT_DIR and must migrate the setter
  (qfn_engine.py:4635-4639); an implementer following the design hunts for a generator that does not
  exist. The fix is one sentence per site: in this tree edit serve/qfn_engine.py directly (it is the
  source); the old generator route is removed. Note for the manager: the run brief's own rule ("change
  engines/qfn/serve/server.py and run tools/saguaro/extract_qfn_engine.py") names the two deleted
  paths - the brief and the tree disagree, and the manager should confirm which governs U4. Not
  blocking: no code in this diff, the file is untouched, and the deletion's substance (the setter
  migrates) is right.
- N2 (citation range off by one line, trivial): DESIGN:218 and DESIGN:337 cite "exl3.cu:2784-2798"
  for EXL3_MV1/EXL3_NT; the EXL3_NT reads are at :2784-2785 (in range) but the EXL3_MV1 `getenv` is at
  **:2799** - one line past the cited range (:2798 is its comment). Widen to 2784-2799.

### Observations (no action)

- O1: the previous round's review (b7a6f78dc9) is itself in this diff as a modified file - expected
  (it is the review deliverable, tracked at exclude :42); its content is the round-1 record and was
  not re-reviewed as code.
- O2: the design's open questions (REPORT:208-235) are honest and complete for a design-only run -
  Q1 (4+2 units ~36.5-47 h vs the row's L x3 / 24-35 h) is a real PLAN-UPDATE candidate for the
  manager, and Q2 (ERNIE_RX ownership) and Q8 (the names.csv CFG-3 review schedule before the
  deletions) are decisions owed before U1/U4 start. The design flags rather than absorbs them, which
  is the right call for a prep plan.
- O3: the tree-wide grep count includes the deliverable markdown files themselves (the design says
  "this document included", DESIGN:226) - my redo reproduced 432 on that basis; consistent.

## Checks (the brief's list, each verified in this worktree)

- **Correctness bugs**: no code in the diff (`git diff --name-status`: four markdown files). The
  design's factual claims re-verified this round: the 410/416/417 inventory arithmetic (my independent
  extraction, above), the tree-wide tally (432 = 414 + 18, exact), the 3a/3b counts (127 + 290 = 417,
  my recount), every fix-round citation (N7/N8 above, plus spot-checks: el_env:2001/el_layers_ok:2031/
  el_open:2053, el_hold_ms ds4_main.cpp:2790-2793, el_take_solo:11645, SLOT_DIR:1646-1648 with the
  `<pack>/slots` default, cs_env:2649-2651, the Knob loop and its guard, SETTINGS.md:1959-1960/:1142/
  :1732-1734, spec.lock:16/:74, tuning/ds4.toml:10-12/:27-28/:29-30, ARCH 3:305/:324-326, ARCH
  6:695/:715-720, ARCH 8:774-781, ARCH 10:841, ARCH 18:1145-1149, ARCH 21:1219-1226, PLAN-migration
  :50-54/:277, SPEC :151/:231/:233 - all land where claimed; the ERNIE-no-PERF-3-row finding holds
  (`grep -ci ernie ref/SPEC-saguaro.md` empty); the eight DECISIONS entries (D-001/007/016/025/027/
  031/034/036) all present and matching the design's characterisations. The two new nits above are
  the only errors found.
- **Behaviour with the feature OFF unchanged**: trivially satisfied - the diff changes no code path
  (`git diff --name-only -- src runtime serve tools config tuning docs wire ref plans spec.lock
  CMakeLists.txt .gitignore` empty).
- **Locks / threads / stdout line interleaving**: N/A - no code. (The design discusses the reader
  thread and BgWriter at the design level only.)
- **Generated file serve/qfn_engine.py**: untouched by the diff. The design's claim about how a port
  change must reach it is wrong for this tree (finding N1 above - the file is the source; the
  generator and engines/qfn/serve are removed, docs/DIVERGENCE.md:719-720). Flagged for the manager,
  who should also reconcile their run brief's rule with the tree.
- **Tests that really exercise the change**: no code changed, the plan names no test module, and none
  was run (correct per the run rules). The design's verification artifact is `scratch/coverage.py` -
  I read it in full and ran it (rc 0); it is now genuinely two-directional (engine-reads subset of
  inventory, which the old pin lacked), and I independently re-derived its engine-read input (410)
  with my own extractor, so the pin's premise does not rest on the coder's extractor alone. No test
  was changed from "answered" to "refused/fails" and no assertion weakened - the diff contains no
  tests; the brief's other FIX-FIRST trigger is not tripped.
- **No paths outside the repo, no secrets**: secret-pattern scan of the three new files: clean (the
  only hits are the word "token" in switch-name prose). Absolute paths: the design and FIX-REPORT
  carry none; the report carries one git-reported exclude location (REPORT:262, `/data/llm/.../
  info/exclude:1763`) - git's own `check-ignore` output, which I reproduced (:1763/:43/:42); the
  exclude file itself was not read by the coder or by me. Observation only, as in round 1.
- **Commit hygiene**: 13 commits in range; each adds/modifies exactly one named file (nine DESIGN,
  two REPORT, one REVIEW-RESULT, one FIX-REPORT); named-path adds (the tracked-status deviations are
  force-adds of exclude-named files, disclosed); no attribution trailers.
- **Run rules (mine)**: no GPU, no engine, no nvidia-smi, no build; no path outside the worktree
  read, listed or written (the one absolute path in play is git's own check-ignore output, above);
  relative paths only; no cd (one compound command of mine ran `cd src/ds4` in a subshell by
  accident - the session workdir was unaffected, `pwd` confirmed the worktree root, and every
  subsequent command used the workdir parameter; no outside path was touched), no git stash, no
  pkill/pgrep -f; scratch files only under scratch/; no sub-agents; no questions asked.

## Plan conformance

PLAN-p7-prep-ds4.md names no PLAN-UPDATE and no RCA as binding. Its required items, each with its
status:

| # | Item (PLAN-p7-prep-ds4.md) | Status |
|---|---------------------------|--------|
| 1 | Read the listed inputs: ARCH 17/18 (+ 1-3, 5-8, 10-11), PLAN-migration P7 row + per-engine exit list, SPEC rules, src/ds4 + the ERNIE sources as they are | done (REPORT:9-47 lists them; I spot-verified the cited lines this round - ARCH 3:305/:324-326, ARCH 6:695/:715-720, ARCH 8:774-781, ARCH 10:841, ARCH 18:1145-1149, ARCH 21:1219-1226, PLAN-migration :50-54/:277, SPEC :151/:231/:233, spec.lock :16/:74, tuning/ds4.toml :10-12/:27-30, the eight DECISIONS entries, the ERNIE55.md numbers - all land) |
| 2 | Design item 1: every DS4 runtime-relevant piece today -> its 1.4 runtime owner, file:line | done (`8715bf2849`; section 1, 21 rows; the plan's named pieces all present - allocations row 1 (48 raw + 184 wrapper call lines, verified exact), K/V rows 2-3, expert residency/prefetch/lend/borrow rows 5-9/12-13, reader row 10, drafter row 15, saves/slot dir row 16, NUMA staging row 17; citations spot-verified this round) |
| 3 | Design item 2: L/M units (3-4 DS4, 1-2 ERNIE), release-sized, dependency order, each with its gate (G2/G3 at the DS4 1214 + xs2 row, GM, decode during a 32K read) and what it deletes | done (`8715bf2849` + fixes; section 2: U1-U4 = L/L/L/M-L (within 3-4), E1-E2 = M/M (within 1-2); dependency order U1->U2->U3->U4, E1 after U1, E2 after U3; every unit carries its gate set (the row's G2/G3-at-1214+xs2/GM/decode-during-a-32K-read per unit, GS everywhere, G4 where behaviour moves - matching ARCH 18:1145-1149 and SPEC :231) and a Deletes list. The 4+2 units' hours (~36.5-47) exceed the migration row's L x3 / 24-35 h - flagged as open question Q1 for the manager, inside the plan's own unit-count range, not a plan violation) |
| 4 | Design item 3: every DS4 switch that today changes behaviour (SAGUARO_DS4_*), each: tuning row / capability / deleted | **done** (the round-1 FIX-FIRST trigger is resolved: `74eaf8d154` + `d7f1432121` + `8aaf2a1c21`. The runtime reads 416 distinct names (410 engine - my independent all-shapes extraction reproduces the set exactly - + 3 kernel-library + 3 serve) + HIP_VMM (configure-time) = 417; all 417 carry exactly one verdict (my recount: 3a 127 + 3b 290 = 417, unclassified 0); the 23 previously-missed names are all classified at their verified read sites; the pin is two-directional, rc 0; the tree-wide tally redone and verified exact (432 = 414 + 18). The behaviour-changing deletions (ELASTIC_*, BORROW, LEND_SHADOW, FAT_*, SLOT_*, READER*, Yoco/rewind, ~37 debug) are named for Ken's CFG-3 review (REPORT Q8)) |
| 5 | Design item 4: risks - where DS4's speed depends on something the runtime does not have yet, each naming the P-phase item that covers it | done (`8715bf2849` + fix-ups; section 4, R1-R15, each with a covering P item; R4's binding glob and R10's ARCH 8 quote corrected in `d7f1432121` - both verified against the tree) |
| 6 | No code changes | done (the diff is four markdown files; verified by name-status and the scoped diff) |
| 7 | REPORT-p7-prep-ds4.md untracked: what was read, open questions for the manager | done with a disclosed deviation - the report exists with both required sections (what was read, REPORT:9-47; nine open questions, REPORT:208-235) but is committed (`e66bc1a55c`, updated `8aaf2a1c21`) rather than left untracked; disclosed at REPORT:256-265, verified accurate this round (check-ignore :1763), house precedent (the sibling reports are tracked; the run instruction required the commit). Substance present; tracking status only - not a skipped item (round 1's N9 judgment, re-confirmed) |

All seven items done; no required item missing or deferred; no test changed or weakened. The two
new findings are nits on design text, not conformance gaps.

Rules checked: none touched (the diff changes no SPEC file; it adds/modifies four markdown files);
the rules the design implements/cites are MEM-1/3/5-9/11-13, CTX-1/3/3a/4/7/8, SCHED-1/2/6/7/9/11/12,
PERS-1..5, DRAFT-1..3, LIFE-4/5/8/15/16/I4/I5, OBS-2/3, CFG-1..5, PERF-3/7/8, DET-1/6, VER-4/5/6
(ref/SPEC-saguaro.md - the brief's plans/arch-next/SPEC-saguaro.md path is absent from this worktree)
and D-001/007/016/025/027/031/034/036 (ref/DECISIONS.md, all eight verified present); the gates
G2/G3/G4/GM/GS are as ref/PLAN-migration.md defines them; review_lint run on this file: OK.

## GPU work owed to the manager

None for this diff - design only, no code to build or run, and the plan names no test module. The
report's GPU list (REPORT:186-206: the clean stamped-build re-measure of both DS4 PERF-3 rows before
the port's first A/B; per-unit GS/G2/G3/GM/G4 + decode-during-a-32K-read + the solo-loop gate; the
quiet-point waits; the pointer-table A/B if P2.5 says so; the 2xP40 ERNIE case; the Windows clang-cl
builds; the ERNIE_RX CI build) is owed to the manager when the port is implemented, and is accurate
as a list (I ran nothing GPU-bound: no CUDA/HIP binaries, no engine, no nvidia-smi).

REVIEW-RESULT.md the only file written and committed (named-path add; it is tracked, so a normal add
suffices despite exclude :42); no code edited; no GPU, no engine, no nvidia-smi; no path outside the
worktree read, listed or written (temp extraction files under scratch/, gitignored); no sub-agents;
no questions asked; relative paths only; no cd .., no git stash, no git add -A; no attribution lines.