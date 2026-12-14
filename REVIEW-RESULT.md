# REVIEW-RESULT - mtp-passes-multicard (SAGUARO_MTP_DRAFT_PASSES on a multi-card layer split, code-only)

**Verdict: MERGE-WITH-NITS.**

Reviewed `git diff cde67168cba1de508992100b75664a22f5af2f84..HEAD` read-only against
PLAN-mtp-passes-multicard.md and REPORT-mtp-passes-multicard.md (here). No correctness bug found;
nothing blocking. One NIT (the report's recorded syntax-check command is not reproducible as written -
the substance it claims is true, re-verified here). Five INFO items (two are the report's own disclosed
judgement calls, confirmed reasonable; the rest are notes for the manager). No GPU touched in this
review: the test module re-run (CPU-only, one at a time), the syntax checks, the nvcc-option probe and
check_hip_compat.py are all off-card; the card checks stay the manager's (section 6 of the report -
confirmed sound and complete, section below). This file replaces the tree's prior REVIEW-RESULT.md
(int-138c's record, MERGE-WITH-NITS, stays in history at 416b65b07f); it is the only file written and
committed by this review.

## 0. The range's structure (what is new, what is record)

The range spans 214 commits in two parts:

- **cde67168..f929de19cf (211 commits) - the base, disclosed, not this run's work.** The branch stood
  at cde67168cb (the 1.3.7-rc1 era, pre-switch) and was fast-forwarded to the plan's stated base
  f929de19cf (REPORT section 0; the reflog confirms: `merge saguaro/q1-int-138c: Fast-forward`,
  commit-free, `saguaro/q1-int-138c` = f929de19cf, cde67168cb verified an ancestor). The int-138b/138c
  portion of that range is recorded in the tree's prior REVIEW-RESULT.md (int-138c, MERGE-WITH-NITS).
  The v1.3.8 merge f929de19cf (parents 416b65b07f + f0411da932, tag v1.3.8) rides in with the base;
  light-checked here only: a real merge whose combined diff is CHANGELOG.md +12 and
  engines/qfn/metal/src/engine/window.cpp +40/-6 (the Mac K/V give-way hotfix) and nothing else, no
  conflict markers anywhere in the tree, VERSION = 1.3.9-beta.1 exactly as the plan names it.
- **f929de19cf..HEAD (3 commits) - this run's work, the review's subject:** 28c6f49f48 (generate.cpp,
  mtp_pass.hpp: +30/-8), 1172276477 (mtp_pass_rows_test.cpp: +9), f6f452e095 (REPORT: +268). Total
  code/test: 3 files, +39/-8 - the report's figure (REPORT section 3) reproduces exactly. Each commit
  carries only its named paths (verified per commit); no attribution trailers in any of the three.

## 1. The change, and why it is correct (file:line throughout)

The bug (REPORT section 1, verified): `MtpDrafter::load` takes the drafter's device from the current
one (`cudaGetDevice(&device_)`, engines/qfn/src/core/mtp.cpp:361) and its shared-weights check
compares it with the solo drafter's (mtp.cpp:368-373, "mtp: incompatible shared weights" at :371);
under --split-layers the solo drafter and the slot drafters live on the last stage's GPU (the
`on_mtp` guard, generate.cpp:7255-7256, scoping mtp.load at :7264 and the slot drafters' loads at
:7359-7383), while the pass runner's setup ran unguarded on the engine thread's device - the primary's
(the only unscoped cudaSetDevice is the SAGUARO_PRIMARY_DEVICE pick, generate.cpp:4619-4633; every
other switch is a save/restore OnDevice, on_device.hpp:10-20). On mangonel's 4x T4 split that is
CUDA0 vs CUDA3 -> the check fails -> the old code `return 1`: the server refused to start. On one card
both are 0, which is why the switch loads on mortar.

The fix (28c6f49f48), checked line by line:

- **The guard**: `const strata::core::OnDevice on_pass(mtp.device());` at generate.cpp:12476, scoped
  to the setup block (12473-12491) - the same pattern the solo drafter's load (on_mtp, :7256) and the
  slot drafters' bind (on_slot_mtp, :12417) already use. OnDevice saves the previous device only when
  it switches and restores only what it saved (on_device.hpp:12-17); a negative device is a no-op
  (on_device.hpp:14), so Metal - where `load` returns before setting `device_` (mtp.cpp:351-359's
  METAL early return; `device_` defaults to -1, mtp.hpp:381) - and the single-card path (current ==
  target) are unchanged no-ops, exactly as the report claims. Nesting composes correctly: `prepare`'s
  own `OnDevice(drafter_.device())` (mtp_pass.cpp:84) finds the device already current under on_pass
  and does nothing. The guard is destroyed at the block's end, so everything after :12491 runs on the
  primary as before - no device leak.
- **The fix is complete for the failure mode**: under on_pass the pass drafter's `device_` equals the
  solo drafter's, so mtp.cpp:368's device comparison passes; the other four conditions cannot fail
  here (the same static `draft_geometry`, `dense_`/`experts_` non-null - the solo load succeeded at
  :7264 or the start ended there - the same `rt_dir_`). The runner's later allocations land on the
  same card: `bind`'s own guard (mtp.cpp:895, shared-head re-check at :909-913), `pass_setup`'s
  self-guard (mtp.cpp:1721-1722), and every round-time method re-guards (mtp_pass.cpp:84, :127,
  :185, :229). The setup session `*bslot_ss.back()[0]` (generate.cpp:12477) is the last stage's slot
  session - the same card the guard selects.
- **The fallback** (the report's disclosed judgement call, INFO-1): a setup/prepare failure now prints
  ONE line (generate.cpp:12482-12484, stderr, single fprintf, single `\n`) and leaves
  `mtp_pass_ok` (new, :7235) false instead of `return 1`. Every downstream path was checked safe with
  the runner NOT set up:
  - the gather gate `strata::core::mtp_pass_gather(mtp_passes_on, mtp_pass_ok, mtp_pass_runner.live())`
    (generate.cpp:18885; the rule, mtp_pass.hpp:89-91) is false without `mtp_pass_ok`, so no window
    gathers: every member takes the per-slot `draft_launch` path (:18898) - the default path, byte for
    byte. `pround` stays empty, so `round_drafts`/`round_begin` (:18913-18916), `round_poll` (:18956)
    and the `refused()`/`drafts_n()`/`drafts()` reads (:18959-18970) are unreachable - the round never
    reaches a half-loaded runner (the report's stated reason for the flag, confirmed).
  - `live_` defaults false (mtp.hpp:597, `MtpPassRunner() = default` at :515), so `live()` on a
    never-set-up runner is a plain false read - the gather gate's third argument is side-effect-free.
  - the seven `mtp_pass_idle` sites (generate.cpp:18220, :18270, :18318, :19524, :19581, :19608,
    :22150) call `idle()` whenever the switch is on, set-up or not: on a never-set-up runner
    `idle()`'s OnDevice(-1) is a no-op and `drafter_.stream()` is nullptr (mtp.hpp:414), so it
    returns true without touching the GPU (mtp_pass.cpp:228-235). With setup-but-prepare-failed the
    runner IS loaded and idle() syncs its real stream on its own card - also safe.
  - `mtp_pass_ok` is written once at start-up before any engine thread runs and read thereafter - the
    same plain-bool pattern as the existing `mtp_pass_why_logged`/`mtp_pass_refused_logged` (:7236-
    7237); no lock, no race.
- **Feature-OFF is unchanged** (the brief's byte-identical check): switch off -> the setup block is
  skipped (:12473), `mtp_pass_ok` stays false, and the gate at :18885 is false exactly as the old
  `mtp_passes_on && !mtp_pass_runner.live()` was. The only runtime delta is that `live()` is now
  evaluated where the old `&&` short-circuited past it - a pure bool member read, no side effect, no
  behaviour change. The new include (generate.cpp:110) adds header-only inline functions; nothing
  under serve/ or tools/ is touched (no new env switch - SAGUARO_MTP_DRAFT_PASSES is already
  registered, serve/env_switches.py:1472).
- **Locks/threads/stdout** (the brief's checklist): no new locks anywhere in the diff (OnDevice is
  not a lock; the runner's only synchronisation is the pre-existing atomic fence, mtp_pass.cpp:249);
  no new threads; both new log lines are one stderr fprintf each, mutually exclusive branches - no
  interleaving, no partial lines. The success line's text is character-identical to the old one
  (verified in the diff; it only moved into the else branch). The fallback line's `vram_free_note()`
  (generate.cpp:246-257) now reads the drafter card's free VRAM rather than the primary's under the
  guard - strictly more accurate than the figure that made the original mangonel log line misleading.

The test (1172276477): five checks pin `mtp_pass_gather` (engines/qfn/tests/core/mtp_pass_rows_test.cpp
:106-110, under the :103-105 comment): gather on switch+set-up+no-round-in-flight; no gather with the
switch off, with a failed setup (the fallback), with another group's round in flight, and with the
switch off and a round somehow in flight - 5 of the 8 combinations, every meaningful one (the three
unpinned are false by `passes_on` alone). The module is registered at engines/qfn/CMakeLists.txt:589-
593 as before. INFO-3 notes what the pin does not cover.

## 2. The report's factual claims, spot-checked

Every file:line the report cites was checked against the tree and is accurate: mtp.cpp:361/:368-373/
:371/:895/:909-913/:1722 and the required-weights list at :493-496 and the expert blobs at :449-460;
generate.cpp:246-257/:5667/:5672-5673 (`mtp_first` requires `o.batch == 0`, so in batch mode the
drafter is never on the first card - confirmed at :5673)/:7235/:7255-7256/:7264/:7355-7393/:7132-
7138/:7652/:12417/:12473-12491/:12482-12489/:18885 and the runtime OnDevice sites (:18218 et al.);
mtp_pass.hpp:89-91; mtp_pass.cpp:47-81/:60/:84/:127/:185/:229; CMakeLists.txt:589-593/:894-899
(the .cpp files ride the host-compiler `strata`/`strata_engine` targets - confirmed: none of the
touched files is a .cu)/:1140; test_repeatable_switches.py:72's --repeatable classification still
holds - its rationale is `mtp_pass_no`'s n < 2 refusal (mtp_pass.hpp:75-80, unchanged) plus
round_drafts' call (mtp_pass.cpp:94), true with or without this fix. The base disclosure (section 0)
and the engine-log absence (bench/card-139 not in the worktree - confirmed) are both accurate. The
ctest module number (#33) matches what REPORT-int-138c.md:116 recorded. "No ROCm on this host"
re-verified (no hipcc, no /opt/rocm). One inaccuracy: NIT-1 below.

## 3. Tests and checks re-run here (CPU-only, one at a time, per the plan's step 3)

| check | result |
| --- | --- |
| `mtp_pass_rows_test` standalone: `g++ -std=c++20 -Wall -Wextra -Iengines/qfn/include` then run | "mtp_pass_rows_test: ok", rc 0, zero warnings |
| the same module via the plan's CPU build (cmake -DSAGUARO_ENABLE_CUDA=OFF -DSAGUARO_BUILD_TESTS=ON, `ctest -R "^mtp_pass_rows_test$"`) | Test #33 Passed, 1/1, rc 0 |
| `g++ -fsyntax-only` on engines/qfn/src/program/generate.cpp and engines/qfn/src/core/mtp_pass.cpp, with the build's own macro form `-DSTRATA_VERSION='"0.1.49.2"'` (CMakeLists.txt:33) | rc 0, zero diagnostics on both |
| `nvcc -fsyntax-only` probe (scratch/review/probe.cu) | "nvcc fatal: Unknown option '-fsyntax-only'" - the report's claim confirmed (nvcc 13.1); the report's g++ -fsyntax-only / nvcc -c equivalents are the right substitutes (the int-138c table, REPORT-int-138c.md:122) |
| `/opt/llm/saguaro/.venv/bin/python tools/check_hip_compat.py` | rc 0, output identical to the report's (the `<string>:1` SyntaxWarning is the tool's own pre-existing output) |

The coder's own run is corroborated by its artifacts under scratch/build/ (empty *-syntax.txt and
*-nvcc.txt diagnostic files, the two .o objects, hip-compat.txt, all dated this run). The nvcc -c
half was not re-run here (not a plan-named test module; the artifacts and the g++ half suffice). No
GPU: no engine, no CUDA/HIP test binary, no nvidia-smi. Review scratch under scratch/review/.

## 4. Findings, by severity

**None blocking, no correctness bug found.**

- **NIT-1 (report accuracy, no code impact).** REPORT section 4's recorded command
  `g++ -fsyntax-only -std=c++20 -DSTRATA_VERSION -Iengines/qfn/include -I/usr/local/cuda/include` is
  not reproducible as written: bare `-DSTRATA_VERSION` defines the macro as 1, which breaks the string
  concatenation at generate.cpp:15677 (`engine=" STRATA_VERSION "`) - run as recorded it fails rc 1
  (reproduced here, scratch/review/syntax-generate.txt). The build defines it as a string
  (CMakeLists.txt:33, `"${PROJECT_VERSION}"` = "0.1.49.2"); with that form both touched files pass
  rc 0 (re-verified here). The coder's empty diagnostic files show the actual runs were clean, and
  REPORT-int-138c.md:129 carries the same shorthand - the recorded command line is imprecise, the
  claim's substance is true. No action owed beyond the manager noting it.
- **INFO-1 (the disclosed judgement call - ratify or revert, REPORT sections 2 and 7.3).** The
  fallback goes beyond the plan's conditional clause ("If that is not possible in this release") -
  the fix WAS possible - resting on the plan's unconditional principle ("a default-off speed switch
  must never stop a server starting"). Confirmed reasonable: an off-card-unverifiable fix should not
  turn the speed switch back into a start hazard, and every post-fallback path is safe (section 1).
  One revert of 28c6f49f48's else-branch restores the old hard-fail. The manager's call.
- **INFO-2 (residual, disclosed - REPORT section 7.4).** Setup succeeds but prepare fails -> the
  runner keeps its own allocations (mapped staging, arena rows, the head-logits carve, the pass
  scratch) until shutdown; MtpPassRunner has no teardown and adding one was out of scope. Nothing
  downstream is squeezed (the sessions and the expert arena are sized/opened earlier - generate.cpp:
  7132-7138, :7652 - and the mangonel failure mode fails at mtp.cpp:368, before any allocation).
  Note for the record: ~MtpDrafter (mtp.cpp:178-...) frees without an OnDevice guard - the same
  pre-existing pattern the slot drafters (also on the last stage's card, also destroyed at shutdown
  without a guard) already ride; the pass drafter joins that set with this fix, but the pattern is
  not new here.
- **INFO-3 (test scope).** The five new checks pin the pure rule `mtp_pass_gather`; they do not pin
  the call-site wiring at generate.cpp:18885 (a future edit dropping `mtp_pass_ok` from the gate
  would not fail the module). That is the house pattern for every mtp_pass.hpp rule this module pins
  (int-138c accepted the same), and the OnDevice fix itself is GPU behaviour no CPU test can reach -
  the manager's card check (section 5) is its test.
- **INFO-4 (base/fast-forward - REPORT section 7.1).** The fast-forward is commit-free and reversible
  by moving the branch pointer if the manager expected the old cde67168cb; the reflog shows exactly
  the disclosed sequence (branch created from saguaro/q1-rel-137 at cde67168cb, fast-forwarded to
  f929de19cf, then the three commits). The plan's base line ("saguaro/q1-int-138c (= v1.3.9-beta.1)")
  was followed literally.
- **INFO-5 (pre-existing staleness, not this run's).** SWITCH-TABLE.md:12's
  SAGUARO_MTP_DRAFT_PASSES row still reads "nowhere yet ... no getenv of the name exists in the
  tree" - stale since int-138c wired the switch (the row predates the wiring; this run changes neither
  the switch's name nor its default). The parity gate the row prescribes is exactly what the report's
  GPU list item 1 carries, so nothing is lost - but the row deserves a refresh whenever the table is
  next touched.

## 5. The manager's GPU list (report section 6) - confirmed, nothing to add

The list stands as written and complete: (1) mangonel, the failing batch's own config (4x T4,
--split-layers, --batch-mtp, --mtp) with SAGUARO_MTP_DRAFT_PASSES=1, one load <= 5 min - the plan's
check; expected: READY with the success line naming the last stage's card, or the one-line fallback
and still READY (either outcome is the fix working; the old code refused to start on both); (2) the
SWITCH-TABLE parity gate - decode 2/4/8 chats greedy, =0 vs =1, accepted tokens identical arm for arm;
(3) the throughput spot (draft-phase time / aggregate tok/s at 2/4 slots, off vs on); (4) one switch-OFF
load to confirm the default path on the split; (5) mortar (RX 9070 XT, HIP) rebuild + one load with
the switch on (the guard is a no-op on one card - regression check); (6) an AMD box's real HIP compile
of generate.cpp / mtp_pass.cpp plus the passes on HIP if the batch asks; (7) the card boxes' full CUDA
engine builds and on-card test suite (this run did syntax checks only). Optional, if convenient while
the box is up: one artificially VRAM-starved start (e.g. --vram-reserve-mib near the limit) to see the
fallback line itself - the gate's logic is pinned off-card (INFO-3), the line's real-card shape is the
only thing no test covers. The report's open question 6 (a tight last T4) is the scenario that would
produce it.

## 6. House-rule compliance

- serve/qfn_engine.py: EMPTY diff across the whole range (the generated-file rule moot, as the report
  states); no serve/ or tools/ file in any of the three commits; env_switches.py unchanged and needs
  to be (no new env switch).
- No paths outside the repo in the diff; no secrets (the only grep hit is the word "tokens" in the
  report's GPU-list text). The report's references to bench/card-139 (absent, disclosed) and the venv
  python (the house interpreter) are both in order.
- Commits: named paths only (2 files / 1 file / 1 file - verified per commit), no `git add -A`
  signatures, no Co-Authored-By / Claude-Session / Assisted-by trailers; the REPORT is force-added
  past the shared info/exclude the house way (the branch's own reports, int-137a/b's and int-138a/b/c's
  all did the same; the PLAN stays excluded/untracked).
- This review: read-only against the tree; REVIEW-RESULT.md is the only file written and committed;
  no code edited; no GPU touched; no sub-agents; relative paths only; no cd .., no git stash; review
  scratch under scratch/review/.