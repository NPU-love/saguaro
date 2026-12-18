VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT.md - p4-unit-2 review (local agent, read-only)

Scope: `git diff 3794f0661c05d99f19877bff36eaeba2cda68a80..HEAD` (base p4-unit-1's reviewed tip; 2 commits -
`8b068d1acd` the move, `d3a8bb5a6a` the report; 7 files, +513/-121) against PLAN-p4-unit-2.md and
REPORT-p4-unit-2.md, every claim re-verified first-hand, CPU only (no GPU, no engine, no nvidia-smi; no CUDA/HIP
binary built or run; the 4 GPU-gated ctest tests skipped, not run). The plan's named checks - the build, ctest, and
the launch-order check - were re-run here, not taken on trust.

**The move is sound.** The map's M4 (turbo/) first slice - R12: the `Turbo` struct + `off()`, `turbo_key` /
`turbo_repick_on` / `turbo_drop_of` / `turbo_skip_of` and the `g_turbo_res` / `g_turbo_ssd` / `g_turbo_skip_live` /
`g_turbo_skip_dirty` globals - moved out of generate.cpp verbatim into `engines/qfn/src/turbo/registry.cpp` +
`include/strata/turbo/registry.hpp` as `strata::turbo::`'s, the 26 reference lines rewritten qualified, the new
CPU-only `strata_turbo` library and the Metal host list gain the file, and the additive `registry_test` pins the
moved behaviour. The re-verified facts: the 94-line block is verbatim - every deleted line is present byte-identical
in the new files (scripted line-by-line check against the base), and each of the 26 added reference lines equals its
deleted counterpart exactly once the `strata::turbo::` qualification is stripped (scripted); generate.cpp's diff is
+27/-120 as reported. The block lived inside generate.cpp's anonymous namespace at the base (the namespace spans
244-3042, the block 1493-1585 - both ranges re-verified), so internal linkage means no external caller could have
existed, and a tree-wide grep finds no reference to any moved name outside the new files, generate.cpp's qualified
calls, and one prose comment (N2). The four globals keep constant initializers (`false` / `0` / `{0}` / `{false}`),
so the TU move carries no static-init-order hazard, and the function-local `said` / `repick` latches keep exactly one
instance per program (the library is linked once) - the same property the per-TU anonymous-namespace statics had.
The library's shape checks out: no link dependency (`strata/program/turbo_skip.hpp` and `repeatable.hpp` are all
inline - re-read), `strata_turbo` added to the `strata` link list inside the CUDA/HIP guard
(engines/qfn/CMakeLists.txt:1270) and to the Metal host list (engines/qfn/metal/CMakeLists.txt:125) - the same two
places p4-unit-1's `draft_glue.cpp` occupies, and the top-level CMakeLists' `maya` target compiles a different,
legacy `src/program/generate.cpp` (388 KB, zero turbo references - verified) which is untouched. Full configure +
build re-run fresh: rc 0, 321/321 steps, zero warnings (scratch/review/configure.log, build.log; CUDA/HIP auto-off -
no toolkit on this host, as the report notes). ctest re-run: 130 tests, 128 pass - `registry_test` Passed (#51,
standalone rc 0, "registry_test: OK", emitting the moved code's four refusal messages verbatim), `draft_glue_test`
Passed (#50), `turbo_skip_map_test` Passed (#20), `platform_numa_test` Passed; the 2 failures are the report's
host-env pair (pool_tasks_test Timeout, pool_cores_test) one for one with its documented pre-move baseline (O3). The
edited 31K-line TU compiles clean after the move (`g++ -std=c++20 -fsyntax-only -DSTRATA_VERSION='"1.3.10"'` over
the engine's includes + the scratch stub `cuda_runtime.h` - verified a copy of metal_compat's, the tree's own Metal
compile gate for this TU - rc 0, zero output, scratch/review/syntax-new.err empty; with CUDA/HIP off the `strata`
target is not in the build, which is exactly why the syntax check matters, and it passes). No launch-trace test
exists in the tree (re-verified: 0 matches over tests/, engines/qfn/tests/, serve/, tools/), and the report's
substitute check arms all hold: the moved bodies touch no device, kernel or clock (registry.cpp re-read - a string
parse, two getenv reads, the stdio refusals and the atomics are the whole of it, so nothing can reorder a launch),
the 26 reference lines are the same statements with the same arguments, and no compile flag or kernel-target input
changed (the CMake diff adds one library source + one test target + one link entry + one Metal source only, so G0's
premise holds and the card-side G0/G1 confirmation is the manager's). Feature-OFF behaviour is unchanged by
construction: the bodies are byte-identical, the call sites are the same statements, the globals' initializers and
the `Turbo` layout (same default member initializers) are unchanged, and with turbo off (no `turbo_drop` /
`turbo_skip` key on the request line) every moved function takes the same early-out as before (drop 0 routes 0;
skip 0 -> `refusal(0, ...)` = 0 -> `bar_of(0)` = 0). No locks, no threads, no stdout writes added (the `said` /
`repick` latches are the same function-local statics, the atomics unchanged, and the four `fprintf(stderr, ...)`
statements are unchanged at the same call sites, so line interleaving is unchanged); serve/qfn_engine.py is a 0-line
diff (7 files, none of them serve/) and no generated file is in the diff, so `tools/saguaro/extract_qfn_engine.py`
is not owed; no out-of-repo paths and no secrets in the diff (scripted scan, 0 matches); both commits add named
paths only and carry no attribution lines. The per-branch collision check was re-run at all seven branches' CURRENT
tips: zero hunks in R12's range for every branch, and zero added/deleted turbo names except p5-conv-identity's two
(N1 - both far outside the range); the other six branches are unchanged since the report (int-p3c's one post-report
commit `de328141d3` is its REVIEW-RESULT review commit, no generate.cpp change), so the unit choice stands. The map
citations check out against `saguaro/q1-p4-split-map:docs/dev/P4-SPLIT-MAP.md` (the scratch copy matches it byte for
byte): R12's row (:158, P3 column "-"), M4's row (:318, "the g_turbo_skip_live fold stays with experts/ until M12" -
honoured: `fold_skip_usage` stays in generate.cpp:12141 with its global references qualified at :12146-12147). The
report's line citations verify (R12 at 1493-1585 at the base - exact; 16558 / 16576-16580 / 20660; int-p5b's BSlot
hunk inserts `int rank` directly after the qualified `Turbo turbo;` line; the p3 16664 hunk carries `Turbo turbo;`
as context - all re-checked against the branch diffs). The fallback's premise - spec/ has nothing left that is
collision-free AND movable - holds: the remaining regions are CUDA-coupled (`mtp.hpp:29` pulls `<cuda_runtime.h>`;
`prefill.hpp:16` -> `session.hpp:22` the same - verified) and M7-blocked, `prompt_draft_kv` (:14431) / `draft_next`
(:30647) are capturing lambdas in live code, matching the deferrals p4-unit-1's review accepted
(ref/REPORT-p4-unit-1.md:48-59,128-130), and R40 reads the slot state (`bslot_ss`, generate.cpp:6954). No test was
weakened: the only test change is the additive `engines/qfn/src/turbo/registry_test.cpp` (+101, ctest 129 -> 130),
which links `strata_turbo` - the library carrying the moved code - and exercises all four functions and the four
globals (off()'s arms; turbo_key's clamp 0/9 + non-number + wire + unrelated-key; repick's default arm; drop_of's
exact/cap/repeatable; skip_of's repeatable + refusal-2 + refusal-3 both arms + bar routing; the globals'
round-trip with save/restore); the one arm the process-once latch cannot re-arm (the SAGUARO_ROUTE_PRIOR repick
refusal) is pinned by `turbo_skip_map_test`, which passes - the test says so at registry_test.cpp:50-53. The report's
hand-check of `tools/test_repeatable_switches.py` (not run - not among the plan's named modules) verifies: its
`switch_reads()` walks `engines/qfn/src` recursively (:773), so the two relocated getenv reads are still found, the
names are still in its REVIEW list (:79-80), and its assertions are membership-only, not file attribution.

## Findings (by severity; no blocking finding)

**N1 (report currency vs a branch that moved 3 minutes after the report - the one the manager should act on).**
REPORT §1.2's table row and §6's bullet say p5-conv-identity "(does not touch generate.cpp)" / "no possible
conflict". That was true at report time - verified: the branch's tip then (`509a215dda`, 21:51:32) vs the merge-base
(`ad5fbaaaa5`) has an EMPTY generate.cpp diff - but `8bb967ed0e` (23:51:38, 3 min 33 s after the report commit
`d3a8bb5a6a` at 23:48:05) added +118/-0 to generate.cpp: the conv_place lambda and the conversation table, carrying
two lines that use the moved names UNQUALIFIED - `Turbo tb;` (8bb967ed0e's generate.cpp:20867) and
`else turbo_key(tb, key, val);` (:20882). No coder fault - the branch moved after the commit - but the record is now
wrong and the integration cost is real, so it is verified first-hand: the 3-way merge of `8bb967ed0e` onto HEAD is
textually clean (`git merge-file` rc 0, zero conflict markers; `git merge-tree` likewise - the branch's five
insertion points are all far from every line the move changed, e.g. its 16664-hunk inserts 16 lines below the
qualified `Turbo turbo;` line), but the merged tree does NOT compile: the unqualified names no longer exist at
generate.cpp's file scope (probe: `g++ -fsyntax-only` on the merged shape fails with "'Turbo' was not declared in
this scope; did you mean 'strata::turbo::Turbo'?" and the same for `turbo_key` - scratch/review/name_probe.err;
the merged generate.cpp carries both lines at :20761/:20776). Whoever integrates p5-conv-identity with this move
must qualify those two lines (`strata::turbo::Turbo tb;`, `strata::turbo::turbo_key(...)`). The move itself is
unaffected: re-verified at all seven branches' current tips, zero hunks in R12's range (the two lines sit at ~20867,
far outside 1493-1585).

**N2 (stale location comment).** engines/qfn/include/strata/program/turbo_skip.hpp:8 still says "The translation
happens once, in turbo_skip_of (src/program/generate.cpp), on its way to the session." - `turbo_skip_of` now lives in
engines/qfn/src/turbo/registry.cpp (registry.hpp:55-58 carries the moved doc comment). Comment-only, no behaviour;
a one-line fix for the next cleanup commit (the move itself is verbatim, and comment fixes are cleanup under the
plan's rule).

**N3 (count).** REPORT §2's table says registry_test "+100"; the diff is +101 (git numstat; the file is 101 lines).
Every other count in the report is exact: generate.cpp +27/-120 (re-derived), CMakeLists +11/-1, metal/CMakeLists
+1, registry.hpp +60, registry.cpp +90.

**O1 (observation, disclosed by the coder).** The report is committed (`d3a8bb5a6a`, force-added past the shared
info/exclude that names REPORT-p4-unit-2.md at line 1739 - verified) against the plan's "untracked" note (PLAN:8) -
disclosed at REPORT §7.5 and in the commit message, with the house rationale (the run instruction's "write it and
commit it" vs the plan's note; the precedent REPORT-p4-unit-1.md, and p4-unit-1 review's O1 treated the identical
deviation as disclosed and not blocking). The report's required contents (regions moved, lines, per-branch conflicts)
are all present. The manager can overrule if the untracked status is wanted after all.

**O2 (observation).** The split-map branch (`saguaro/q1-p4-split-map`) is still not in this history; the map was
read via `git show` and copied to scratch/p4/P4-SPLIT-MAP.md - re-verified byte for byte against the branch's
docs/dev/P4-SPLIT-MAP.md; ref/P3-JOBS.md is absent from this tree, as the report states (REPORT §7.2). The manager
may want that branch merged first so the next P4 unit re-finds anchors with `tools/gen_region_map.py` instead of by
hand.

**O3 (observation - the host-env failures).** The two ctest failures (pool_tasks_test Timeout, pool_cores_test) and
platform_numa_test's -j4 flakiness are this host's pre-existing NUMA/CPU-pool environment: the report shows them
pre-move (127/129 baseline), p4-unit-1's review recorded the same set, and my re-run at HEAD reproduces exactly the
report's post-move fresh-dir result (128/130, platform_numa_test Passing). A card host's status is the manager's
(REPORT §5.3).

## GPU / manager list (verified as listed in REPORT §5; none run here)

1. The `strata` target's real builds with the moved file: CUDA (nvcc), HIP (hipcc), Metal (macOS - the
   engines/qfn/metal/CMakeLists.txt:125 change is compile-unverified on this Linux host; registry.cpp carries zero
   cuda names - no `<cuda_runtime.h>` include at all, plain C++20), Windows clang-cl (registry.cpp is plain C++20
   with no intrinsics - re-read).
2. G0 (build-identical `.text`/`.rodata` + kernel list) on the CUDA and HIP arms - the plan's per-commit gate for a
   flags-unchanged move; the premise holds here (no compile flag of any existing target changed). G1 is not owed (no
   behaviour path changed) unless the manager wants the belt-and-braces run.
3. The host-env test failures' status on a card host (pool_tasks_test, pool_cores_test; platform_numa_test's
   flakiness).
4. The p5-conv-identity integration (N1): qualify the branch's two unqualified turbo-name lines when rebasing it
   onto this move.

## Plan conformance

Every requirement of PLAN-p4-unit-2.md (one paragraph of requirements; the inherited P4 items listed too), each
re-verified first-hand:

| # | Plan requirement | Status |
|---|---|---|
| 1 | Base = p4-unit-1's reviewed tip 3794f0661c; read ref/REPORT-p4-unit-1.md (what moved, what was left in spec/ and why) and the split map | done - base verified (`git rev-parse 8b068d1acd^` = 3794f0661c); ref/REPORT-p4-unit-1.md present, and the deferrals it records match the ones this report cites; the map read via `git show`, scratch/p4/P4-SPLIT-MAP.md verified byte for byte against `saguaro/q1-p4-split-map:docs/dev/P4-SPLIT-MAP.md` (O2); ref/P3-JOBS.md absent from this tree, as the report states |
| 2 | Per-branch check over the 7 named branches (p3-memory-modes, p3-foreign-pressure, p3-pause-engine, p3-mem-thread-pregrow, p5-conv-identity, int-p3c, int-p5b); move the next spec/ region they touch least, or - if spec/ has nothing collision-free - the map's lowest-collision unit, saying why | done (REPORT §1, commit 8b068d1acd) - re-run at all seven branches' CURRENT tips: zero hunks in R12's range for every branch; turbo-name edits zero except p5-conv-identity's two (N1, outside the range, branch moved after the report); spec/'s remaining regions verified CUDA-coupled (mtp.hpp:29, prefill.hpp:16 -> session.hpp:22 pull `<cuda_runtime.h>`) and M7-blocked, matching what p4-unit-1's review accepted (ref/REPORT-p4-unit-1.md:48-59,128-130); fallback = M4 turbo/, the map's row verified (R12 P3 column "-", M4 note honoured) |
| 3 | A verbatim move commit (explicit state struct for the captured locals), separate from cleanup | done (8b068d1acd) - verbatim re-verified line by line (all 94 block lines present byte-identical in registry.cpp/hpp; the 26 reference lines qualify-only, scripted); no state struct owed: nothing captured (the block is free functions + file-scope globals in the anonymous namespace, base 244-3042); no cleanup commit - the report states the move forced none (REPORT:5), the p4-unit-1 precedent identical |
| 4 | Behaviour identical: the build | done, re-run first-hand: fresh configure rc 0 + full build rc 0, 321/321 steps, zero warnings (scratch/review/configure.log, build.log; CUDA/HIP auto-off - no toolkit on this host) |
| 5 | Behaviour identical: ctest | done, re-run: 130 tests, 128 pass - registry_test Passed (#51, standalone rc 0), draft_glue_test Passed (#50), turbo_skip_map_test Passed (#20); the 2 failures are the report's host-env pair (pool_tasks_test Timeout, pool_cores_test) one for one with its documented baseline (O3); 4 GPU-gated tests skipped, not run |
| 6 | Behaviour identical: the launch-order check p4-unit-1 used | done - no launch-trace test exists (re-verified, 0 matches over tests/, engines/qfn/tests/, serve/, tools/); the report's substitute arms re-verified: the moved bodies touch no device/kernel/clock (registry.cpp re-read), the 26 reference lines are the same statements/arguments, no compile flag or kernel-target input changed (CMake diff adds one library + one test target + one link entry + one Metal source); plus -fsyntax-only rc 0 on the edited 31K-line TU, re-run first-hand (scratch/review/syntax-new.err empty) |
| 7 | REPORT-p4-unit-2.md: regions moved, lines, expected conflicts per active branch | done (d3a8bb5a6a) - regions (§2 table), lines (re-derived: generate.cpp +27/-120 exact, CMake +11/-1, metal +1, hpp +60, cpp +90, test +101 not the report's +100 - N3), per-branch conflicts (§6 - re-verified; the p5-conv-identity row is stale at review time, N1). Committed rather than the plan's "untracked" note - the disclosed deviation, house way, prior reviews' precedent (O1) |
| 8 | Inherited ref/PLAN-migration.md P4 item 1 (ARCH units; explicit state structs; one unit per commit; moves separate from changes) | done for this unit - one turbo/ slice, one move commit, moves only; the state-struct design the remaining M8/M4-target regions need is a change (the map's rule) and belongs to the later wave (REPORT §7.1, §7.3) |
| 9 | Inherited P4 item 2 + exit gates (Windows clang-cl; G0 per commit where flags unchanged, else G1+G3; Windows CI green; Mac gated) | manager-owed by the plan's own wording - no Windows/GPU/Mac on this host; listed in REPORT §5 and re-listed above; the plan's own checks (build, ctest, launch-order) ran here |

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md is absent from this worktree and its whole history - no glob hit, no git-log hit, ref/SPEC-saguaro.md likewise; the move touches no env/flag/protocol/config/wire surface any spec rule names - the two getenv reads moved verbatim with the body; tools/review_lint.py is present and run on this file: OK).

## Process

REVIEW-RESULT.md the only file written outside scratch/ and the only thing committed (named-path force-add past the
shared info/exclude that names it at line 42 - `git check-ignore` confirms it is excluded, the house way every prior
review took; never `git add -A`); no code edited, nothing else committed; no GPU, no engine, no nvidia-smi, no
CUDA/HIP binary; no path outside the worktree read, listed or written (the only gitdir access was git's own
`git check-ignore` / `git rev-parse --git-common-dir` resolution); the plan's named checks run one at a time, CPU
only, logs under scratch/review/; relative paths only; no cd, no git stash, no pkill -f/pgrep -f; no sub-agents; no
questions asked (unattended); no Co-Authored-By / Claude-Session / Assisted-by lines.