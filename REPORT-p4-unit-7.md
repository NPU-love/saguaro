# REPORT-p4-unit-7.md - P4 item 1's seventh step: the next unit out of QFN main() (sched/, R63's decode_turn)

Base: p4-unit-6 (d26ba0f25e). Branch: saguaro/q1-p4-unit-7. Move commit: 88d2af8fc6 (4 files, +91/-15);
cleanup commit: 2a571e3a3e (1 file, +1/-1 - the p4-unit-6 review's N1, kept out of the move commit by the
plan's "separate from any cleanup" rule).
CPU only throughout: no GPU binary, no engine, no nvidia-smi; the GPU-owed list is section 5 (listed, not run).
Read first: REPORT-p4-unit-6.md + REVIEW-RESULT.md (what moved, the nits N1-N5), REPORT-p4-split-map.md,
the map itself (saguaro/q1-p4-split-map:docs/dev/P4-SPLIT-MAP.md via git show; copies in scratch/).

## 1. The unit and why

The plan scopes this unit to sample/ (the map's M9) or sched/ (M10), the lowest-collision unit per the map.
sample/ is the lower-collision unit (one colliding region - R48) - but it still has **no movable slice at all**,
re-verified here first-hand at current coordinates (p4-unit-5/6's grep pattern `cuda|CUDA|Cuda|\.dev\b|device|Device`
over each region's current range): R34 (9700-10370): 38 device lines; R48 (15760-16131): 23; R60 (18732-19340):
13; R88 (7634-7699): 8 - the counts identical to p4-unit-5/6's, every region device-coupled, failing the
launch-order check p4-unit-1 used, as p4-unit-3's report struck it and p4-unit-4/5/6's re-verified (unit-6's
review N3 confirmed it). The same choice: sched/ (M10), not sample/ (M9).

sched/ collides against the 16db family (p3-delete-engine-refusals / p3-delete-solo-session / rocm-pressure-swap)
and layer-pause-reuse-zero in R62/R73/R74/R71 (the hunk scans, map coordinates at 8136ddd990) - but R63's
**decode_turn** (map 19896-19946; the lambda at 19758-19765 on the base d26ba0f25e) is collision-free AND
device-free AND self-contained: the serve loop's turn driver, which main() held as a `[&]` lambda:

    auto decode_turn = [&]() -> bool {
        if (!pump(true)) return false;
        while (!grouped && pipe_inflight())
            if (!pump(false)) return false;
        return true;
    };

Collision-free: zero hunks from any of the plan's 6 active branches over its lines and its single call site
(24526 pre-move / 24523 post-move) - verified in the hunk scan at the survey's tips and re-verified at the
branches' CURRENT tips by section 6's merge simulations (generate.cpp auto-merges against all 6, both sides
present, zero markers). Device-free: three statements - two `pump` calls, one `pipe_inflight` call, one
`grouped` read; zero cuda names (mechanical). Self-contained: a pure function of three main() locals (the const
grouped flag + the pump/pipe_inflight closures), one caller.

**p4-unit-6's decode_turn strike, reconsidered** (its section 1's table struck "R62 pipe_drain (19747) / R63
decode_turn (19755) - depend on pump (the unmoved, colliding callee)"; the same reconsideration pattern as
unit-6's own section 7.3 for stage_quiet, which unit-6's review accepted): the move touches pump not at all -
pump stays in generate.cpp byte-identical, with its collision hunk (the 16db family's old-19643, current ~19502,
inside pump's body) untouched; decode_turn's single call site (24523) carries zero hunks from any branch; and
the callee's contract is unchanged - decode_turn called the same pump closure before the move and calls it after
(injected as a std::function member; neither closure is ever reassigned - grep-verified: each `auto` lambda is
declared once, no assignment to either name anywhere in generate.cpp), at the same point in the serve loop, in
the same order. Whatever the 16db family or a later p3-grow-path does inside pump, the moved decode_turn sees it
through the same call - exactly unit-6's section 7.3 argument for stage_quiet (whose callees' collision lines
were ~800 lines away), applied here to a callee whose collision is inside the callee's own body, with the moved
function's diff ~250 lines from it. The merge simulations are the evidence: clean against all 6 (section 6).

The survey (what else was struck, and why - every candidate read before the choice; line numbers current):

| candidate | struck because |
|---|---|
| R31 remainders (slot_drop, the carve loop) | slot_drop is device (OnDevice + cudaFree/munmap); the carve loop is control flow + device; the env IIFEs (batch_slot_reclaim, regroup_on) have no captures to move - moving them would move an env read (the env-ban surface) and they are config/'s (P6's) |
| R38 init_prompt_paths (11782) / own_fits | device (sp.init over a stream, cudaMemGetInfo, the OnDevice guard) - p4-unit-4's strike, re-verified |
| R52 plan_round / learn_round | the BSlot barrier (bs[] is vector<BSlot>; BSlot is main's, 16470) + ver.batch_captures() (device) |
| R61 regroup (19341) / landed (19352) | device via stage_verifier(k).batch_launch_ready (core/verify.cpp:5062: OnDevice + cudaEventQuery) |
| R61 group_active (19373) / R62 lane_in (19582) | main()-local BSlot type barrier |
| R61 end_slots_vram (19399) | calls slot_end (R57, unmoved) + the BSlot barrier + PGroup (18875) |
| R62 pump (19422) | device + collision (the 16db family's old-19643 hunk, current ~19502, inside its body) |
| R62 pipe_drain (19752) | BatchStallWatch/BatchStallPhase are generate.cpp's anonymous-namespace types (562/593, the anon ns at 246; the map's R08, obs/'s) - not visible from sched/ - plus ~25 call sites |
| R63 add_main_streams (19789) | ConvStreams barrier (the file-scope type, 2378, the map's R22, unmoved) + device |
| R67 cy_yield_line / adm_* | int-14d's rank-key hunks (old 20592/20618) + p5-conv's conv_place (old 20816) collisions; serve/ per the map's M6 |
| R71 sync_stages / read / run / deeper | device (OnDevice, device_sync, cudaSuccess) + layer-pause's old-22213..22415 hunks |
| R73 the read-beat gate / ms / cy_done / the cy loop / take / make_piece / queue_pieces / finish | stage_prefill (R68, device, unmoved) / no captures / AdmJob barrier (20846) / R73's collision hunks / checkpoint+device |
| R74 adm_run | collision (R74's hunks, the 16db family's old-23850-23953) |
| R32 solo_* | M20's deletion - p3-delete-solo-session (16db01c3af) is active on exactly that deletion |
| R35 the chunk plan | M14 = mem/, not sched/ |
| R34/R48/R60/R88 (sample/) | device - the counts above |

The branches moved during the unit (four of the six tips advanced past the survey's - section 6 lists each):
the collision conclusions were re-verified at the current tips by the merge simulations (generate.cpp
auto-merges against all 6; the new generate.cpp hunks - engine-refusals' 19535-19547 and rocm-pressure's
92/3427/18727-18797/24827-24952, in their base 16db01c3af's coordinates - miss 19758-19765 and the call site
(24526 pre-move / 24523 post-move)). decode_turn is R63's
only movable slice; after it, M10's remainders all carry the strikes above - the next unit needs a fresh map
pass or the manager's call (section 7.6).

## 2. The move (88d2af8fc6)

Verbatim, explicit state struct, separate from any cleanup (the plan's rule; p4-unit-3/4/5/6's method).

**The struct** (include/strata/sched/group_policy.hpp, +24/-3, 113 -> 134 lines): `DecodeTurnState` (124-129) -
the three locals the lambda's `[&]` captured: `const bool& grouped` (main's 7216 declaration - declared once,
never written after, so the reference sees what the capture saw), and - the series' first callable-carrying
state - `std::function<bool(bool)> pump` and `std::function<bool()> pipe_inflight`, holding **copies** of the
19422/18921 closures (neither lambda is ever reassigned - grep-verified - so the copies call the same code the
capture called, one indirection later; disclosed, section 7.4). Built in main() at the lambda's exact position
(19758-19761: the 4-line pointer comment + the construction 19762; 31,274 -> 31,271 lines), so every scope that
saw the lambda sees the struct - the single consumer (24523, inside the serve loop nested in that scope)
included. New include: `<functional>` (25). The header stays device-free - the callables are injected; nothing
in the header reads a device, a kernel or a clock.

**The body** (src/sched/group_policy.cpp, +10/-0, 83 -> 93 lines): the lambda's four statements with only the
four capture reads rewritten through the struct - `pump` -> `st.pump` (x2), `grouped` -> `st.grouped` (x1),
`pipe_inflight` -> `st.pipe_inflight` (x1) - plus the signature (explicit `bool` return, the state struct as the
single parameter named `st`) and the re-indent (12 -> 4; the nested line 16 -> 8). Diffed mechanically against
the base (scratch/p4/verbatim_check.py; the base region saved pre-move in scratch/p4/base_decode_turn_region.txt):
**clean** - the moved body is identical modulo exactly those disclosed rewrites.

**The call site** (generate.cpp 24523, +1/-1): `if (!decode_turn()) return 1;` ->
`if (!strata::sched::decode_turn(decode_turn_state)) return 1;` - the same statement in the same position in the
serve loop with the same condition. decode_turn has exactly one caller (grep-verified: generate.cpp's only two
mentions pre-move were the definition 19760 + the call 24526; tree-wide post-move, only the 4 moved files
mention it - section 3), so - unlike p4-unit-6's stage_quiet,
whose two consumers took the std::function by value - there is no wrapper: the qualified call replaces the
lambda call inline, and the struct construction is the only new glue in main().

**The test** (src/sched/group_policy_test.cpp, +51/-3, 260 -> 308 lines): +5 checks across 3 scopes
(build-invariant by design - no `#if`, no env read, no pools, fake callables only; a `<string>` include for the
call log): the no-pipe arm (270: pump(true) ok, no pipe in flight - the turn is one pump + the drain loop's
first condition read), the grouped arm (274: the drain loop skipped even with the flag's write AFTER the
construction - the reference sees it, as the capture did), the drain-loop arm (286: a pipe in flight once -
pump1, inflight, pump0, inflight, the exact call sequence), and the two failure arms (296/303: pump(true)
failing ends the turn before the drain loop; pump(false) failing inside it ends the turn there). The test header
comment gains the unit-7 mention (the house pattern). No test weakened: additive, the suite count unchanged at
131, nothing answered -> refused.

**No CMake change** (the zero-CMake-surface move, like p4-unit-4/6): strata_sched + its runtime-target link +
the test seat are p4-unit-3's; the new test arms build nothing beyond std::function/std::string/std::vector - no
new link, no new file, no flags. generate.cpp gains nothing on the build side (the include is p4-unit-3's; the
strata target is GPU-gated, so the TU's only compile gate on this host is the syntax check, section 3).

**Lifetime**: the struct is const, aggregate-initialized at the lambda's position; all three locals are declared
above it (7216 / 18921 / 19422), in the same scope; the single consumer (24523) is inside the serve loop nested
in that scope, so the struct outlives every call; the std::function members own copies of the closures, and the
closures capture main()'s locals by reference - called only within main()'s lifetime, exactly as the capture's
calls were; no static-init issue (all inside main()). The merged-output sanity checks (section 6) confirm the
struct and the qualified call survive the merges with the active branches.

**The cleanup commit** (2a571e3a3e, 1 file, +1/-1): the p4-unit-6 review's N1 (queued "next-cleanup") - the
hpp header comment's `stage_quiet_of` naming (no such function; the function is `stage_quiet`, hpp:113/cpp:79) -
one word in the comment, no code touched; kept as a separate commit because the plan scopes the move commit to
"separate from any cleanup". The move commit 88d2af8fc6 is pure.

## 3. Tests (CPU only, the plan's named checks, one at a time)

| check | command | result |
|---|---|---|
| baseline configure | `cmake -S engines/qfn -B scratch/build-p4u7-base -G Ninja -DSAGUARO_BUILD_TESTS=ON` (CUDA off - no nvcc/hipcc on this host; cmake 3.31.6, ninja 1.12.1, g++ 14.2.0) | rc 0 |
| baseline build | `cmake --build scratch/build-p4u7-base` | rc 0 (**325/325** steps; zero warnings - `grep -ci warning` over the log: 0) |
| baseline ctest | `ctest --test-dir scratch/build-p4u7-base -j4` | **129/131** - the 2 failures are this host's known env pair: pool_tasks_test #101 (Timeout), pool_cores_test #118; 4 GPU-gated skips (#112 expert_multi_test, #114 native_hadamard_test, #115 tq_cpu_parity, #116 tq_cpu_parity_avx2) - one for one with p4-unit-3/4/5/6's baselines |
| generate.cpp syntax check (pre-move) | `g++ -std=c++20 -fsyntax-only -DSTRATA_VERSION='"1.3.10"' -I scratch/p4/stub -I engines/qfn/include -I engines/qfn/metal/include -I runtime/mem/include engines/qfn/src/program/generate.cpp` | rc 0, zero output (the stub: a copy of engines/qfn/metal/include/metal_compat/cuda_runtime.h + the CUDART_VERSION 12060 define - p4-unit-1..6's method) |
| post-move build (fresh, full) | `cmake -S engines/qfn -B scratch/build-p4u7-post ...` + `cmake --build scratch/build-p4u7-post` | rc 0 (**325/325** steps; zero warnings) |
| the unit test (the moved code's) | `./scratch/build-p4u7-post/group_policy_test` | **OK, rc 0** - the three "saguaro generate: --batch-groups auto:" stderr lines are the resolve_groups_auto arms' said lines (unchanged from p4-unit-4/5/6); the new arms print nothing |
| post-move ctest | `ctest --test-dir scratch/build-p4u7-post -j4` | **129/131** - the same set one for one |
| final-state re-verification (after the cleanup commit) | incremental build + the unit test + ctest on scratch/build-p4u7-post | build rc 0, group_policy_test OK rc 0, ctest **129/131** - the same set one for one |
| generate.cpp syntax check (post-move) | the same command | rc 0, zero output (the edited 31,271-line TU compiles clean) |
| verbatim check | `/opt/llm/saguaro/.venv/bin/python scratch/p4/verbatim_check.py` | clean - the moved body identical modulo the disclosed rewrites (signature + 4 capture reads + re-indent) |
| source-text pins | `grep -rn 'decode_turn' serve/ tools/ tests/ runtime/ engines/qfn/tests/` | **none** (rc 1) - no test or tool names the moved code; tree-wide, only the 4 moved files mention decode_turn (`grep -rln` over engines/ serve/ tools/ tests/ runtime/ config/ docs/) |
| env-read surface | the moved body reads no env (0 getenv lines in the diff); the new test arms add no env_put | unchanged - no env read moved, the env-ban surface is untouched |
| launch-trace test | `grep -rl 'launch.trace\|launch.order\|kernel.order' tests/ engines/qfn/tests/ serve/ tools/` | **0 matches** - the check the plan asks for does not exist in this tree (as p4-unit-1..6 re-verified); the substitute arms are section 4 |
| generated-file / engine diff | `git diff --stat d26ba0f25e..HEAD` over serve/qfn_engine.py, serve/server.py, engines/qfn/serve/ | 0-line diffs - no generated file in the diff; no out-of-repo paths in the code diff; no secrets |
| EOF newlines | `tail -c1` over the 3 sched files | unchanged - all three still end without a trailing newline (the edits inserted before the closing namespace line / the final brace); 826 files tree-wide lack the newline, so a dedicated pass is the right vehicle, not a partial fix here (section 7.9) |

## 4. The launch-order check the plan asks for

**No launch-trace test exists in this tree** (re-verified as p4-unit-1..6 did - the grep above, 0 matches).
What was checked instead, for "no kernel launch order changes" - p4-unit-1's three arms:

1. The moved body contains no kernel launch, no CUDA call and no device interaction at all: three statements -
   two `st.pump(...)` calls, one `st.pipe_inflight()` call, one `st.grouped` read, all through the state struct.
   Zero cuda names in the moved text (grep count: 0 - mechanical). They cannot reorder a launch. The callees
   (pump's body, which does the device work) are untouched and stay in generate.cpp at the same position; the
   call graph decode_turn -> pump / pipe_inflight is the same graph as before the move (the same closures,
   injected) - a moved caller's body cannot reorder the launches its callee makes inside the callee's own body.
2. The single consumer line is the same statement in the same position with the same condition - `if (!...)
   return 1;` inside the serve loop's batch/pipe branch, the expression swapped from the lambda call to the
   qualified call (24523). The diff was reviewed hunk by hunk (`git show 88d2af8fc6`): the lambda's 8 lines out,
   the 5-line construction block in, the 1 call line swapped - nothing else.
3. No compile flag, kernel source, or kernel-target input changed: the move has **no CMake change at all**
   (section 2) - no engine library, no kernel target, no file list, no flag; the moved code is in no kernel
   target by construction (a sched/ library function the engine binary calls through). G0's premise holds (as
   p4-unit-4/6's); the card-side G0 confirmation is the manager's (section 5).

## 5. GPU work owed to the manager (listed, not run)

1. The `strata` target's real builds with the moved file: CUDA (nvcc), HIP (hipcc), Metal (macOS - no macOS on
   this host; the file list is UNCHANGED this move - no new file, group_policy.cpp is already on the Metal host
   list from p4-unit-3), the gfx906-HIP-compat arm, Windows clang-cl (P4 item 2's rule - decode_turn is plain
   C++20 + `<functional>`, no intrinsics; the new test arms are build-invariant: no `#if`, no env read, no pools).
2. G0 on the CUDA/HIP arms (G1 not owed - no numerics, no kernel change, no behaviour path changed: the moved
   code is the always-on path).
3. group_policy_test on a HIP build: the 5 new arms are build-invariant - only the pre-existing #else guard
   arms' checks are build-dependent, unchanged from p4-unit-3/4/5/6.
4. The host-env pair's card-side status (pool_tasks_test Timeout + pool_cores_test - this host's known pair,
   one for one across p4-unit-3/4/5/6/7's baselines and post-moves).

## 6. Expected conflicts per active branch

Simulated at the branches' CURRENT tips with `git merge-tree --write-tree HEAD <branch>` (git 2.47.3; the whole
tree merges, so every file is covered - p4-unit-5/6's method), post-move, with a pre-move control run at
d26ba0f25e (the base) to verify every conflict is pre-existing: **all 4 files this move touched merge CLEAN
against all 6 tips** - zero conflict blocks in any of them; **every branch's whole-tree conflict set is
byte-identical to its control's** (diffed - zero added conflicts):

| branch (tip) | this move's 4 files | whole-tree conflicts | notes |
|---|---|---|---|
| p3-delete-engine-refusals (b394d0cb3c) | clean | CMakeLists.txt, REVIEW-RESULT.md, config/settings.toml, engines/qfn/CMakeLists.txt, serve/server.py, tools/settings_schema.py, tools/test_gen_tuning_table.py, tools/test_settings_schema.py | all pre-existing (the identical set at the control); **the tip moved during this unit** (16db01c3af -> b394d0cb3c: the slice 1d7ea3545c + the report 64bc9c1e3d + the review b394d0cb3c - the p4-unit-5/6 review-N5 pattern); their generate.cpp hunk (19535-19547, slot_grow_or_end's tail, in their base 16db01c3af's coordinates) misses 19758-19765 and the call site; merged generate.cpp sanity-checked: 32,278 lines, 0 markers, the struct + the qualified call present, the old lambda gone |
| p3-delete-solo-session (16db01c3af) | clean | the same 8-file set | pre-existing (identical at the control); unchanged tip; merged generate.cpp: 32,280 lines, 0 markers, both sides present |
| int-14d (9c3dbe3a49) | clean | REVIEW-RESULT.md | pre-existing (structural); **the tip moved during this unit** (e9e97cd4cb -> 9c3dbe3a49: the ledgers fix 18c0355005 (config/docs/tools) + the report 9c3dbe3a49 - generate.cpp untouched since e9e97cd4cb); merged generate.cpp: 32,306 lines, 0 markers, both sides present (their rank-key hunks auto-merge; the merged tree carries this move's group_policy files whole) |
| p5-conv-identity (ecec473d36) | clean | REVIEW-RESULT.md | pre-existing (structural); the tip moved after p4-unit-6's simulation (4403d8b297 -> ecec473d36: the re-review's REVIEW-RESULT.md only); merged generate.cpp: 31,389 lines, 0 markers, both sides present (their conv_place auto-merges); the branch's N1 Turbo-carry stands for whoever merges it (p4-unit-6's section 6) |
| layer-pause-reuse-zero (e039c6ad99) | clean | the same 8-file set | pre-existing (identical at the control); **the tip moved during this unit** (4ba434fa4f -> e039c6ad99: the review's REVIEW-RESULT.md only - generate.cpp untouched since 4ba434fa4f); merged generate.cpp: 32,308 lines, 0 markers, both sides present (their old-22213..22415 hunks auto-merge, ~2,400 lines from the moved definition) |
| rocm-pressure-swap (061a39bf32) | clean | the same 8-file set | pre-existing (identical at the control); **the tip moved during this unit** (16db01c3af -> 061a39bf32: the pressure work + the report + the review); their generate.cpp hunks (92/3427/18727-18797/24827-24952, in their base 16db01c3af's coordinates) miss 19758-19765 and the call site; merged generate.cpp: 32,337 lines, 0 markers, both sides present |

The REVIEW-RESULT.md conflict is structural and pre-existing: every unit's review overwrites the shared file, so
any two branches conflict on it at merge time - it exists between the base and every branch above, with or
without this move. The 8-file set (CMakeLists/settings/server/tools) is the pre-existing pregrow/pause-family
set p4-unit-5's review N1 and p4-unit-6's section 6 documented. Zero added lines mentioning
decode_turn/DecodeTurnState/decode_turn_state across all 6 branches' diffs (the hunk scan, per branch); the
pins grep is section 3.

## 7. Open questions, deviations

1. **The report's tracking status** (the plan's "untracked" note vs the run instruction's "write and commit it";
   the plan's line names REPORT-p4-unit-6.md - the previous unit's report, already committed at 11e345250b - a
   stale template reference; this unit's report is REPORT-p4-unit-7.md per the run instruction):
   committed per the run instruction, force-added past the shared info/exclude that names REPORT-p4-unit-7.md
   (line 1849; git's own check-ignore confirms) - the house way (REPORT-p4-unit-1..6.md's precedents; p4-unit-6's
   review N2 accepted the same). The tracking status is the only deviation.
2. **The unit choice** (sched/ M10, not sample/ M9 the lower-collision unit): sample/ has no device-free movable
   slice (section 1, re-verified first-hand at current coordinates - the counts identical to p4-unit-5/6's) -
   the same choice p4-unit-3/4/5/6's reports made and their reviews accepted (unit-6's N3).
3. **p4-unit-6's decode_turn strike, reconsidered** (section 1): its survey struck decode_turn as "depend[ing] on
   pump (the unmoved, colliding callee)". The move touches pump not at all (zero-diff; the collision hunk inside
   pump's body is untouched), the single call site carries zero hunks from any branch, the callee's contract is
   unchanged (the same closures, injected, called at the same point in the same order), and the merge simulation
   is clean against all 6 - the same reconsideration pattern p4-unit-6's section 7.3 used for stage_quiet
   (accepted by unit-6's review), applied to a callee whose collision is inside the callee's own body. Disclosed
   as a reconsidered strike, with the evidence.
4. **The series' first callable-carrying state struct**: the prior units' structs carried data locals by
   reference; DecodeTurnState carries the two closures as std::function members **by value** (copies). Behaviour
   identical - neither lambda is ever reassigned (grep-verified), so the copies call the same code the capture
   called - but the indirection is new to the series and disclosed here; the alternative (a template struct with
   the body in the header) was rejected to keep the file conventions (plain struct in the hpp, body in the cpp).
   The flag stays a const reference, as the capture had it.
5. **The call site is rewritten** (1 line, 24523) - unlike p4-unit-6's stage_quiet, whose consumers were
   zero-diff (they took the std::function by value): decode_turn has exactly one caller and no std::function
   consumer, so the qualified call replaces the lambda call inline. The struct construction is the only new glue
   in main(); no wrapper was needed.
6. **M10's next slice is the manager's call**: after decode_turn, R63's remainder is add_main_streams (the
   ConvStreams barrier + device); R62's pump is device + collision, pipe_drain is the BatchStallWatch barrier;
   R71/R73/R74 carry collisions + device; R31/R38/R52/R67's remainders are device/barrier/collision; R32's
   solo_* is M20's deletion (p3-delete-solo-session active on it). M10 is exhausted of collision-free,
   device-free, self-contained slices - the next unit needs a fresh map pass (the map's M10 row predates units
   3-7) or the manager's decision on a barrier-bound slice (e.g. moving BSlot/ConvStreams first, the map's M7).
7. The namespace (strata::sched per the tree's convention - p4-unit-3's question 1 stands).
8. The split-map branch is still not in this history (the map + report read via git show; copies in
   scratch/P4-SPLIT-MAP.md, scratch/REPORT-p4-split-map.md).
9. The three sched files' pre-existing missing EOF newlines preserved as-is (p4-unit-4's review N4, p4-unit-6's
   review N4, next-cleanup - verified: all three still end without a trailing newline; 826 files tree-wide lack
   it, so a dedicated pass is the right vehicle, not a partial fix here).
10. **Four of the six active branches' tips moved during the unit** (engine-refusals, rocm-pressure,
    layer-pause, int-14d - section 6 lists each move): the survey's collision conclusions were made at the
    earlier tips; the merge simulations re-verified them at the current tips (zero added conflicts, generate.cpp
    auto-merges everywhere, both sides present in every merged output). The p5-conv tip also moved since
    p4-unit-6's simulation (its re-review's REVIEW-RESULT.md only).

## 8. Rules checked

No GPU, no engine, no nvidia-smi (the GPU-owed list confirmed, not run); worktree containment (relative paths
only; scratch/ for the split-map copies, the hunk scans and the lambda scanner, scratch/p4/ for the stub, the
base region, the verbatim script, the merge-sim script, the sims, the merged outputs, the logs;
scratch/build-p4u7-base + scratch/build-p4u7-post for the builds); one commit per step with named-path adds
(never git add -A - the move commit 88d2af8fc6 adds exactly the 4 changed files, the cleanup commit 2a571e3a3e
exactly the hpp, the report commit will add exactly this file); no git stash, no pkill -f/pgrep -f, no cd
outside the worktree; the plan's named tests run one at a time (build, ctest, the launch-order check's
substitute arms); no test weakened (additive +5 checks, the ctest suite's count unchanged at 131, nothing
answered -> refused); no sub-agents; no questions asked; no Co-Authored-By / Claude-Session / Assisted-by lines;
serve/qfn_engine.py + server.py 0-line diffs (the extract tool not owed; no generated file in the diff); no
out-of-repo paths in the code diff; no secrets.