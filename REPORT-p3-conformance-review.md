# REPORT-p3-conformance-review - the read-only conformance review of int-p3d, delivered

The run of PLAN-p3-conformance-review.md, carried out step by step on `saguaro/q1-p3-conformance-review`
at base HEAD `16db01c3af` (the int-p3d review tip). READ-ONLY as the plan says: no code changed, no
build, no test module run (the plan names none - see "Tests"), one file written (the review, left
UNTRACKED per the plan's own wording) and this report committed.

## What changed

Nothing in the tree. The review's deliverable is `REVIEW-p3-conformance.md` (untracked, per the plan's
"REVIEW-p3-conformance.md (untracked)"): per item PASS / GAP / WRONG with refs, the item-14 list, the
ledger audit, the CB2 gap list, and the F1-F12 fix list for beta.4. The plan's "(untracked)" is kept
even though the run brief says "commit after each numbered step": steps 1-4 changed no tracked file
(read-only analysis), and the plan names exactly one committed artifact for this run - nothing. The
manager can take the review in with `git add -f REVIEW-p3-conformance.md` if the int-p3a/b/c
REVIEW-RESULT precedent is wanted instead; this report carries every finding's substance so the tree
needs nothing.

## What the review found (summary; the detail and every file:line is in the review)

Verdict scale: PASS / GAP / WRONG. No WRONG findings. The gaps are one shape: the P3 libraries landed
with CPU tests and several are wired into the engine (the load-time planner, the expert evictables for
the pressure path, the vision-loan and foreign-pressure Brokers, the HostArena, the binding verdict +
start lines, the settings reader, the modes' glue, the over-allocation reporting per D-041), but the
grow/pause/pregrow/conv-owned-K/V call sites are not - documented deferrals (grow-path steps 2-4 left
out at int-p3c as FIX-FIRST, p3-pregrow-wiring routed out of the pregrow merge, P2.5 never run so the
binding probe was never merged).

Per item (PLAN-migration P3 items 1-12; 13 is waves E/F, out of scope, noted):

1. Claims + config validity - **GAP**: ClaimBook matches MEM-6/CTX-1/CTX-2 (claims.hpp:33-124) but is
   unwired (slot_admit_fit G:19286 books no claim); the planner at load (G:4334/5645/8330), --plan,
   the setup suggestion (70a4d2b17a) and the --settings-file source all PASS, over-allocation per D-041.
2. Broker + give-way table - **GAP**: library + the pinned-order test (giveway_order_test.cpp vs the
   SPEC's nine steps) PASS; wired for external pressure/vision/host give; Broker::grow never called for
   admission/K/V growth.
3. Evictables - **GAP**: ranks 5/7 wired for pressure (evict_experts, G:18673/18707); the conversations'
   ranks 1/3/6 carry only the table's face (IdleVram/ReturnAfterGive G:17437-17438, release actions stay
   the old lambdas - G:17428-17430); PLE/page-cache (ranks 2/4) library-only, no holder (G:18660-18662);
   return_after_give_total PASS; give_floor = 128 still compiled (G:17856, wave E); kRecentS = 120.0
   provisional - no DECISIONS entry for the measured value (VER-5/Q6 ship blocker).
4. Pauses/displacement/deadlock break - **GAP**: pause_path.hpp + displace.hpp landed with tests (86 +
   the both-finish pin) but nothing is wired - no BPAUSE/BRESUME producer, G never calls sched::displace;
   LIFE-8/9, SCHED-9/9a unenforced at runtime (the biggest behavioural gap).
5. Line protocol - **GAP**: the QE side PASSes (all three lines as heartbeats, test_line_pause.py 9
   tests); the engine emits BWAIT only (memory/vision/game).
6. Conversation-owned K/V + binding - **GAP** (largest): ConvChunks unwired; the binding verdict +
   start lines PASS and honestly disclose copy as the arm (slot_binding.hpp:51-55); the binding probe
   does not exist (p3-binding-probe never merged, P2.5 absent); pointer tables correctly absent.
7. Pre-grow + HostArena + step_overhead - **GAP**: HostArena wired (layer.cpp:821-855, G:8404) PASS;
   step_overhead delivered (tests/perf/step_overhead.cpp, CMake seat on the fake) PASS; the mem worker +
   pregrow wiring unwired (404edc015d's own message; -> p3-pregrow-wiring).
8. Memory modes - **PASS** (reworked per D-041): lock.hpp/cpp + the dedicated load step (G:8330-8478),
   VmLck+VmPin check, a failed pin continues shared loudly, dedicated never starts the pressure thread;
   the real-mlock runs are the manager's.
9. Force - **PASS as re-scoped by D-041**: no force_config anywhere (settings warn-and-ignore,
   settings_file.hpp:116-117); over-allocation reporting engine -> INFO -> /metrics/health -> the gate's
   refusal, all four layers landed (a9d8075f3b/d737601194/1bbced4f98/87c161b56d). The Monitor red-tail
   half is the q1-ctx-bar-unbacked line, not an ancestor of this tree.
10. Vision loan - **PASS**: server-side scaling (server.py:3224-3372) + the engine's Broker loan with
    the in-flight rule, BWAIT vision + saguaro_wait_vision_total, VOVER absorb/peak-raise/>2x flag
    (vlen_loan_test 54).
11. Foreign pressure + unloaded wait - **PASS** with one disclosed dependency GAP: the qe4/bl31 paths
    REPLACED by the one Broker path (cb09952f12), the game wins, regrow K/V-first, dedicated silent;
    the own-use figure is the Ledger view until P2 item 3's NVML/DRM-fdinfo sources (mortar matters).
12. Update check - **PASS**: --plan --settings-file --json per config before switching (saguaro.py:4521-
    4537), the three offers reworded for D-041 (:4478-4482), the unattended stop + update_blocked note,
    test_update_check.py.

Cross-cutting: no @rule tags on any new P3 test and spec.lock still carries every P3 rule as
`pending: P3` - expected until wave F's p3-l1-scenarios, but a beta.4 blocker (VER-1/VER-3 cover none
of the new mechanisms until then). ref/SPEC's CTX-3/CTX-7/MEM-11 force_config wording is stale against
D-041 (the code follows D-041; the SPEC text does not).

Item 14 (the plan's step 2): the review lists FIFTEEN places generate.cpp still does memory policy
itself (admission's fit, growth's verdict, the serial fit, the give band + give_floor, when-to-give,
the guaranteed-context arithmetic alongside the planner, the idle-park policy, the conversations'
release actions, the pressure execution, the loan's wire handling, pre-grow at the admit tail, the host
registration policy, the dedicated orchestration, the session-save/idle reclaim, the solo fit). The
libraries-with-tests half of item 14 PASSES; "main() only calls them" FAILS for the deferred paths -
GAP, with the deferrals documented. No new lambda beyond a call site was added by the waves.

Ledger audit (the plan's step 3): the raw_alloc lint enforces engines/ over the twelve tokens and
passes with an EMPTY allowlist; every routed allocation is named by an owner. Outside the ledger: the
RAM tier's std::malloc (expert_source.cpp:4410) and posix_memalign (:4398) arenas (invisible to the
lint's token list), the model-file mmap views (:808/:1542/:1771), the route's declared kNoNode host-tag
gap (per-node rows are node-0-only), and the Ledger records rather than allocates until the DeviceArena
(which does not exist). The RAM-tier give-back: the old 1.3.x stage path IS replaced by the Broker, but
the "reports givable but gives 0" shape SURVIVES at the evictable layer - ExpertRamEvictable::
releasable() (evict_experts.cpp:334-340) does not mirror relieve_ram_floor's zero guards
(expert_source.cpp:3572-3583: pinned-unregistered cudaHostAlloc arena, Windows, non-aligned, exchange
active), so the broker over-counts rank 5 and can fall short. The manager's ram-tier-giveback-zero
reference is not in this tree; if it names the context-bar line (q1-ctx-bar-unbacked), that line is not
an ancestor of int-p3d - stated in the review.

CB2 gaps (the plan's step 4): twelve listed in the review - the four-backend builds of the merged tree
(first of all: every wave's G changes were syntax-checked only), the load lines on real hardware, the
real-mlock dedicated run, the vision loan end to end, mortar's game pressure (where the own-use source
shows its approximation), G1 on the merged tree, G3 with the wired paths, the pause runs (blocked by
F2), GM re-read for D-041, the RAM-tier give-back in production, setup/update on a real host, and the
unloaded-model wait with a real foreign process.

The fix list before beta.4: F1-F12 in the review (grow-path wiring; pause wiring or descope;
p3-pregrow-wiring; P2.5 + binding probe + conv-K-V wiring or descope; register ranks 1-4/6; recent_s
measured + signed; wave F's spec.lock/@rule pass; restate item 14's exit; the releasable() guard
mirror; SPEC round 5 for D-041; route/allowlist the malloc-family arenas + the kNoNode gap; P2 item 3's
per-process sources).

## Files

- `REVIEW-p3-conformance.md` - written, UNTRACKED per the plan (the deliverable; ~330 lines).
- `REPORT-p3-conformance-review.md` - this file, committed with `git add -f` (REPORT-*.md is on the
  shared info/exclude - the house way for the integration/conformance reports, REPORT-int-p3d's precedent).
- No other file touched. `git status` is clean besides these two.

## Tests run and their results

None. The plan is read-only and names no test module to run ("Run ONLY the test modules the plan
names" - it names none), so nothing was built or run: no ctest, no serve/tools suite, no lint re-run.
Every finding is static - file reads, greps and the git history (the merge map, the branch reviews' and
integration reports' recorded test counts are cited as recorded, not re-verified: ctest 99/99,
pause_path_test 86, mem_worker_test 85, grow_path_test 49, pressure_test 74, host_pressure_test 92,
vlen_loan_test 54, lock_test 67, memory_modes_test 47, serve 2138, tools 3188 with the documented
pre-existing set - all from the int-p3a/b/c/d reports). The lint states (raw_alloc rc 0, empty
allowlist, check_env_ban 3116/2263) are taken from the int-p3d report's records plus the allowlist file
itself. If the manager wants the review's findings re-proven by runs, the candidates are the CPU-only
seats above plus tools/lint/raw_alloc.py - none needs a card.

## GPU work left for the manager (none of it runnable here)

The review's CB2 list is the manager's card work; carried and extended:

1. The engine's CUDA (mangonel 13.x, Paul 12.x) / HIP (mortar) / Metal (Mac) / Windows builds of the
   merged int-p3d tree - every wave's generate.cpp delta was syntax-checked only in this lineage.
2. The CB2 card batch per CARD-TESTS.md for waves B-D (the branch reports' lists stand): G1/G3 rows
   with the give-way under decode, the admission/resume ms, CB1 G1/G3 arms not yet run on the merged
   tree, mortar's game-pressure steps (with the F9 rank-5 caveat), the dedicated pin run (D-041 shape),
   the vision-loan picture run, the over-allocated smoke config (never the gate).
3. p3-pregrow-wiring's toolkit build + the real-backend mem-worker run (int-p3d report's list).
4. The card-box serve suite (int-p3d report's list).
5. The GM/VER-4 re-read for D-041 on the production configs (the impossible-config step is now
   warn-and-flag, not refuse).

## Open questions (for the manager)

1. The deferral policy: F1-F4 leave items 1/2/3/4/6/7 partially delivered at beta.4. Land the wiring
   before CB2, or descope those rules from 1.4.0 explicitly (the spec.lock pending lines would then
   stay pending past P3's exit, which VER-1's "the pending list only shrinks" reads against)?
2. The int-p3c review's F1 (the grow-path merge under an unrecorded manager override) - ratified in
   version control, or is the d1aaf1a24d content to be re-landed through F1's redo? This review takes
   the merged content as the base's truth (it is sound and inert) and lists the wiring as F1.
3. ram-tier-giveback-zero: the issue reference is not in this tree. If it names the context-bar
   reporting line (q1-ctx-bar-unbacked, not an ancestor here), the answer is "that path is not in
   int-p3d"; if it names the evictable-layer mismatch, F9 is the fix. Which was meant?
4. kRecentS: who runs tools/measure/agent_gaps.py (P0 item 6) and signs the value (F6)? P3-BREAKDOWN
   Q6 says P3 cannot ship before the DECISIONS entry exists.
5. The plan's "(untracked)" for the review vs this run brief's "commit after each numbered step":
   resolved for the plan (the review stays untracked, disclosed here); the manager may want it tracked
   after reading.
6. F10: should the SPEC round-5 update (CTX-3/CTX-7/MEM-11 vs D-041) land before beta.4's docs freeze,
   or is DECISIONS.md's D-041 (the single log, VER-5) sufficient for the gate?

## Rules checked

This review touched no code, so no rule's outcome changed. The rules the review CHECKED against (the
plan's step 1 ask), each with the verdict in the review: MEM-1, MEM-2, MEM-3 (the sources' dependency),
MEM-4, MEM-5, MEM-6, MEM-7, MEM-8, MEM-9, MEM-10, MEM-11, MEM-12, MEM-13; CTX-1, CTX-2, CTX-3, CTX-3a,
CTX-7 (as amended by D-041), CTX-8; LIFE-8, LIFE-9, LIFE-10, LIFE-11, LIFE-I1, LIFE-I2; SCHED-2,
SCHED-3, SCHED-9, SCHED-9a, SCHED-11; DRAFT-3; DET-4; ERR-8, ERR-10, ERR-12; OBS-3, OBS-4; PERF-7,
PERF-9; PLAT-5; CFG-1; VER-1, VER-3, VER-4, VER-5, VER-6; DECISIONS D-001, D-002, D-008, D-020, D-025,
D-026, D-027, D-030, D-031, D-032, D-033, D-038, D-039, D-041.

## Mechanics

No GPU, no CUDA/HIP test binary, no engine started, no nvidia-smi. Worktree-contained: relative paths
only, nothing read/listed/written outside it; scratch/ untouched (no temp files were needed). No test
module run (none named). No sub-agents. No questions asked mid-run. No cd, no git stash, no pkill -f/
pgrep -f. One commit at the end (the report; the review is untracked per the plan), named-path add
(never git add -A), no Co-Authored-By / Claude-Session / Assisted-by lines. The run was interrupted
once (a host move) and resumed from the evidence gathered before it - no step was repeated or skipped.