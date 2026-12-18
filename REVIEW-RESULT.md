VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT.md - p4-unit-1 review (local agent, read-only)

Scope: `git diff 3e8b7b5176960ff6710d7672a40cd6d36ea4d447..HEAD` (base int-14c; 2 commits - `361cebfd63` the move,
`031105b5fe` the report; 7 files, +349/-46) against PLAN-p4-unit-1.md and REPORT-p4-unit-1.md, every claim re-verified
first-hand, CPU only (no GPU, no engine, no nvidia-smi; no CUDA/HIP binary built or run). The plan's named checks -
the build, ctest, and the launch-order check - were re-run here, not taken on trust.

**The move is sound.** The spec/ unit's first slice (the map's R04 + R11) moved out of generate.cpp verbatim into
`engines/qfn/src/spec/draft_glue.{cpp,hpp}` as `strata::spec::`'s, the 12 call lines rewritten qualified, the CPU-only
`strata_spec` library and the Metal host list gain the file, a new additive unit test pins all four moved bodies. The
re-verified facts: the four bodies diff byte-identical against the base (the only deltas the two comment lines, now in
the header at `engines/qfn/include/strata/spec/draft_glue.hpp:19-22,25,28`, and `chain_tail`'s dropped
`strata::spec::` qualification at `engines/qfn/src/spec/draft_glue.cpp:25` - the new file is already in that
namespace, as the report discloses at REPORT:43-45); the old functions lived in generate.cpp's anonymous namespace
(base 243-3074, which spans both 270-284 and 1508-1523), so internal linkage means no external caller could have
existed, and a tree-wide grep finds no reference to any of the four names outside the new files and generate.cpp's
qualified calls (the only other mentions are prose at DESIGN-qwen4-dflash2-metal.md:92,151 - no test or tool pins any
moved name, re-verified: `grep -rln 'df2_vram_note\|chain_tail\|extra_sources' serve/ tools/ tests/` is empty); the
full configure + build is rc 0 (317/317 steps, fresh under `scratch/review/build`); ctest is 129 tests with
`draft_glue_test` Passed (standalone rc 0, "OK") and the failing set exactly the report's pre-existing host-env three
(platform_numa_test - the NUMA mapping assertion at engines/qfn/src/platform/numa_test.cpp:68, pool_tasks_test -
timeout, pool_cores_test - 40 logical processors; none of their sources touches the moved code); the edited 31K-line
TU compiles clean after the move (`g++ -std=c++20 -fsyntax-only -DSTRATA_VERSION='"0.1.49.2"'` over the engine's
includes + the fake-compat headers + the scratch stub `cuda_runtime.h`, rc 0, zero lines of output -
`scratch/review/syntax_head.log`; note with CUDA/HIP off the `strata` target is not in the build - it sits inside the
`if(SAGUARO_ENABLE_CUDA OR SAGUARO_ENABLE_HIP)` guard at engines/qfn/CMakeLists.txt:712 - which is exactly why the
coder's separate syntax check, REPORT:77, matters, and it passes); no launch-trace test exists in the tree (re-verified
by search of tests/, engines/qfn/tests/, serve/, tools/), and the report's stated substitute check is sound - no moved
body touches a device, a kernel, an env or a clock (re-read: a string formatter reading one inline bool -
draft_glue.cpp:15, vector math - :25-31, and a lock-free static-vector registry walk - :33-38 over
engines/qfn/src/spec/draft_source.cpp:8-11), the call lines are the same statements with the same arguments, and no
compile flag or kernel-target input changed (the CMake diff adds one library source and one test target only, so G0's
premise holds and the card-side G0/G1 confirmation is the manager's, REPORT:99-108). Feature-OFF behaviour is
unchanged by construction: all four functions are reached only under `o.lookup_chain > 0`
(generate.cpp:28300,28429,28721,30695,30904,31034) or a DFlash2 bind/prepare failure (:7540,30339,30343), and with
the feature off no moved code runs and every surrounding statement is byte-identical. No locks, no threads, no stdout
writes added (the three `fprintf(stderr, ...)` statements are unchanged); serve/qfn_engine.py is a 0-line diff (the
generator rule not engaged) and no generated file (wire codecs, env_switches.py, the tuning header, stubs.cpp) is in
the diff; no out-of-repo paths and no secrets in the code; both commits add named paths only and carry no attribution
lines. The per-branch collision check was re-run at both the report-time tips and the current tips: no p3 branch's
generate.cpp diff touches the moved regions (base 270-284, 1508-1523) or any of the 12 rewritten call lines, and not
one added line across the five p3 branches mentions a drafter/spec name (the single hit is the English word "spec" in
a p3-foreign-pressure comment); p5-conv-identity and p5-drop-line-protocol have no commits touching generate.cpp.
The unit choice (spec/, the map's M8) and every map citation the report rests on check out against the split map
(R04/R11 rows carry an empty P3 column and assign to spec/ - scratch/p4/P4-SPLIT-MAP.md:149,157, which matches
`git show saguaro/q1-p4-split-map:docs/dev/P4-SPLIT-MAP.md` line for line; M8's dependency on M7 and the BSlot note at
:327; M9 owning R60's verdicts at :328; R91's `RouterLookahead` being a file-tier page warmer, not a token drafter -
engines/qfn/include/strata/core/expert_source.hpp:377, generate.cpp:9671 "It only warms pages" - against ARCH 8's
"spec/  Drafters + Controller", ref/ARCH-saguaro.md:46; `prompt_draft_kv`'s cuda coupling via prefill.hpp:16 ->
session.hpp:22 `<cuda_runtime.h>`). No test was weakened: the only test change is the additive
engines/qfn/src/spec/draft_glue_test.cpp (+106, ctest 128 -> 129), which links `strata_spec` - the library carrying
the moved code - and exercises all four functions (chain_tail's shape/64-cap/empty-history at
draft_glue_test.cpp:45-75, the extra-sources forwarding through a recording source at :76-86, df2_vram_note on both
`geo::kQwen4` arms with save/restore at :87-103); no existing test file is in the diff. Nothing answered -> refused.

## Findings (by severity; no blocking finding)

**N1 (report accuracy - the one the manager should act on).** REPORT:55-56 and REPORT:129 state that `draft_next`
(R84) is "inside the solo decode path - `p3-delete-solo`/the map's M20 is slated to DELETE it". The tree's own
references do not say that: the map's M20 row lists only "R32/R77/R79/R80 (the solo path), the refusal texts (R70,
R76)" (scratch/p4/P4-SPLIT-MAP.md:353); the map's R84 row carries an EMPTY P3 column and assigns R84 to
"app/ + experts/ + spec/ + gpu/" (:286); PLAN-migration's P3 item 13 deletion list (ref/PLAN-migration.md:202-205)
names the solo session, the BGEN->GEN rewrite, `solo_vram_fit`, `SAGUARO_ELASTIC_SLOTS_MIB`, `give_floor`, the
refusal texts and two QE classes - not `draft_next`; and the --serve solo decode loop is ALREADY gone
(engines/qfn/src/program/generate.cpp:7081, "PLAN-solo-loop-removal step 4: the solo decode loop is gone") -
`draft_next` (:30740, called at :31048) sits in the main context's speculative-decode loop (the R84 region opening at
:30280), which is live code. The quoted rule ("P4 spending a move restructuring code about to go is wasted work") is
real but lives at ref/REPORT-p4-split-map.md:115, in section 4.5 about R32/R77-R80 - not about R84. The deferral
DECISION itself still stands on grounds the report also states: the map's M8 row depends on M7 (:327), and moving
`draft_next` needs a state struct over main()'s `[&]` captures - a change, barred by the plan's "moves separate from
changes" and the map's 4.2 rule - and REPORT:128-130 keeps R84 in M8's scope. But the manager should strike the
"slated to DELETE" claim from the record: `draft_next` is not on any deletion list in this tree and is real M8-wave
work, not a deletion candidate. Non-blocking: no code at stake, and the report's scope note (R84 stays in M8) is
correct either way.

**N2 (report accuracy).** "11 call sites" (REPORT:38, :93, :114) - the move rewrites 12 call LINES:
generate.cpp:7540, 28301, 28302, 28431, 28721, 30339, 30343, 30696, 30697, 30698, 30905, 31034 (3x
`df2_vram_note`, 2x `chain_tail`, 2x `extra_sources_reset`, 5x `extra_sources_append`). And generate.cpp's diff is
+13/-45 (git numstat), not the report's "-46/+13" (REPORT:38). The code is complete and correct - no unqualified
reference to any moved name remains anywhere (tree-wide grep) - only the report's counts are off by one/two.

**N3 (report accuracy).** The per-branch table's p3-force row (REPORT:17) says "+687/-193"; the diff at the
report-time tip (`87c161b56d`, 18:00:38, six minutes before the move commit) measures +692/-193. The
p3-foreign-pressure row (+1021/-497) matches its report-time tip (`e0ca7b5545`) exactly, and both branches have since
moved further (tips now `4eb8c2001a` / `0f3f34ff8d`); the overlap check was re-run at the current tips and still
holds (no hunk touches the moved regions or the call lines). The other three rows (grow-path +691/-201,
memory-modes +878/-197, vision-loan +793/-193) match the measured three-dot diffs exactly.

**O1 (observation, disclosed by the coder).** The report is committed (`031105b5fe`) against the plan's "untracked"
note (PLAN:11) - disclosed at REPORT:134-137 with the house rationale (the shared exclude names
REPORT-p4-unit-1.md; the force-add past it is the house way, the precedent being REPORT-p5-engine-client.md /
REPORT-p5-drop-line-protocol.md). Every prior review of this repo treated the identical deviation as disclosed and
not blocking (int-1311b's course, per the sm61-q8rows1-off and int-p40-pr1923 reviews); the report's required
contents (unit, line counts, per-branch conflicts) are all present. The manager can overrule if the untracked status
is wanted after all.

**O2 (observation).** The three ctest failures are this host's NUMA/pool environment, re-run first-hand at HEAD and
matching the report's documented pre-move baseline set one for one (REPORT:73,76); a card host's status is the
manager's (REPORT:107-108). The report's open question 1 (the split-map branch `saguaro/q1-p4-split-map` is not in
this base's history; the map was read via `git show` and copied to scratch/p4/) is verified: docs/dev/P4-SPLIT-MAP.md
is absent from this tree, and the scratch copy's rows match the branch's file line for line - the manager may want
that branch merged first so the next P4 unit re-finds anchors with `tools/gen_region_map.py` instead of by hand.

## Scope note: the remaining M8 regions are not plan items

PLAN-p4-unit-1.md requires moving the ONE unit the per-branch check picks, under "moves only" and "moves separate
from changes", per the split map. Of spec/'s M8 regions (scratch/p4/P4-SPLIT-MAP.md:327), only R04 + R11 are movable
now: R45/R69 touch the slot state and the map says to coordinate them with M7's BSlot split (:327 - a struct split is
"a change, not a move", ref/REPORT-p4-split-map.md:78-82); R60's verdicts belong to M9/sample/ (:328); R91's
lookahead is a file-tier predictor, not a drafter (N1's citations above); R84's `draft_next` needs the same state-
struct work M7 owns. The report moved the maximal moves-only slice and stated each region's reason (REPORT:47-61);
that is conformance to the plan's constraints, not a skipped item, and it is disclosed in full (REPORT §2, §7). The
one reason that does not hold up is N1's `draft_next` deletion claim.

## GPU / manager list (verified as listed in REPORT §5; none run here)

1. The `strata` target's real builds with the moved file: CUDA (nvcc), HIP (hipcc), Metal (macOS - the
   engines/qfn/metal/CMakeLists.txt:124 change is compile-unverified on this Linux host; the file uses no CUDA names,
   so metal_compat is not even in its path), Windows clang-cl (PLAN-migration P4 item 2 / D-021; `draft_glue.cpp` is
   plain C++20 with no intrinsics - re-read - and the clang-cl block only flags src/kernels/cpu/*.cpp,
   engines/qfn/CMakeLists.txt:3433).
2. G0 (build-identical `.text`/`.rodata` + kernel list) on the CUDA and HIP arms - the plan's per-commit gate for a
   flags-unchanged move; the premise holds here (no compile flag of any existing target changed). G1 is not owed (no
   behaviour path changed) unless the manager wants the belt-and-braces run.
3. The three host-env test failures' status on a card host (platform_numa_test, pool_tasks_test, pool_cores_test).

## Plan conformance

Every requirement of PLAN-p4-unit-1.md (it is one paragraph of requirements; the ref/PLAN-migration.md P4 items it
names as binding reading are listed too), each re-verified first-hand:

| # | Plan requirement | Status |
|---|---|---|
| 1 | Read ref/PLAN-migration.md P4, ref/ARCH-saguaro.md and the split map | done - all three cited (REPORT:3,9,53-56); the map is not in this branch's history and was read via `git show`, copy at scratch/p4/P4-SPLIT-MAP.md, verified line-for-line against `saguaro/q1-p4-split-map:docs/dev/P4-SPLIT-MAP.md` (O2) |
| 2 | Per-branch generate.cpp check over the 7 named branches; say in the report which unit and why | done (REPORT §1, commit 031105b5fe) - re-run at report-time AND current tips: no p3 hunk touches the moved regions or the 12 call lines; no added line mentions a drafter/spec name (the one hit is prose); p5 branches touch generate.cpp not at all; unit = spec/ (M8) with the per-branch table |
| 3 | Move commit: code moved verbatim into engines/qfn/src/<unit>/, an explicit state struct replacing the captured locals it used, call sites rewritten | done (361cebfd63) - verbatim re-diffed (only the disclosed comment relocation + `chain_tail` qualification); the state-struct item is vacuous for this slice: all four are free functions capturing nothing (REPORT:45-46, bodies re-read); 12 call lines rewritten qualified, same statements/positions/arguments (generate.cpp:7540,28301-28302,28431,28721,30339,30343,30696-30698,30905,31034) |
| 4 | The move commit separate from any cleanup commit | done - one move commit (361cebfd63), no cleanup commit; the report states the move forced none (REPORT:5) |
| 5 | Behaviour identical: the build | done, re-run first-hand: fresh configure rc 0 + full build rc 0, 317/317 steps (scratch/review/configure.log, build.log; CUDA/HIP auto-off - no toolkit on this host, as the report notes REPORT:72) |
| 6 | Behaviour identical: ctest | done, re-run: 129 tests, draft_glue_test Passed (Test #50; standalone rc 0 "OK"); the 3 failures are the report's pre-existing host-env set, matching its documented pre-move baseline (125/128, same three) one for one (O2) |
| 7 | Behaviour identical: bitwise check that no kernel launch order changes (compare the launch-trace test if one exists; else say what was checked) | done - no launch-trace test exists (re-verified); REPORT §4 states what was checked instead, and each arm re-verified here: no moved body touches a device/kernel/env/clock, the call lines are identical statements, no compile flag or kernel-target input changed (G0's premise); plus the -fsyntax-only rc 0 on the edited TU re-run first-hand (syntax_head.log empty) |
| 8 | REPORT-p4-unit-1.md: the unit, line counts moved, conflicts expected with each active branch | done (031105b5fe) - unit + why (§1), line counts (§2: 15/8/7 lines, re-derived; generate.cpp +13/-45 - N2's count nits), per-branch conflicts (§6, re-verified). Committed rather than the plan's "untracked" note - the disclosed deviation, house way, prior reviews' precedent (O1) |
| 9 | Inherited ref/PLAN-migration.md P4 item 1 (ARCH units; explicit state structs; one unit per commit; moves separate from changes) | done for this unit - one spec/ slice, one commit, moves only; the state-struct design the remaining M8 regions need is a change (the map's 4.2 rule, ref/REPORT-p4-split-map.md:78-82) and belongs to the M7/M8 wave (scope note above) |
| 10 | Inherited P4 item 2 + exit gates (Windows clang-cl; G0 per commit where flags unchanged, else G1+G3; Windows CI green; Mac gated) | manager-owed by the plan's own wording - no Windows/GPU/Mac on this host; listed in REPORT §5 and re-listed above; the plan's own checks (build, ctest, launch-order) ran here |

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md is absent from this worktree - find + git ls-files +
this branch's history; the move touches no env/flag/protocol/config/wire surface any spec rule names; the change is a
pure code relocation plus an additive test); tools/review_lint.py is present and run on this file: OK.

## Process

REVIEW-RESULT.md the only file written outside scratch/ and the only thing committed (named-path force-add past the
shared info/exclude that names it - `git check-ignore` confirms it is excluded, the house way every prior review
took; never `git add -A`); no code edited, nothing else committed; no GPU, no engine, no nvidia-smi, no CUDA/HIP
binary; no path outside the worktree read, listed or written (the only gitdir access was git's own `git check-ignore`
resolution); the plan's named checks run one at a time, CPU only, logs under scratch/review/; relative paths only; no
cd, no git stash, no pkill -f/pgrep -f; no sub-agents; no questions asked (unattended); no Co-Authored-By /
Claude-Session / Assisted-by lines.