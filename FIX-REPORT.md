# FIX-REPORT - p3-conv-owned-kv: the fixes for REVIEW-RESULT.md (round 2)

Base: `36dae70196` (the round-2 review). Role: fix. This pass addresses the round-2 review's two blocking
findings and its one nit. The round-1 fix pass (for review `2d9166ea31`) is recorded in history at
`548db4a15e` and this review re-verified every one of its findings closed in source and tests. **No GPU
anywhere:** no CUDA/HIP test binary run, no engine run, no `nvidia-smi`; the plan's CPU test modules re-run one
at a time in a fresh `scratch/fix-report-build` (cmake -S engines/qfn -DSAGUARO_BUILD_CONVERSATION_TESTS=ON,
rc 0). The card work is listed for the manager at the end.

| finding | what changed / why not |
|---|---|
| B1 (FIX-FIRST) | no code change - the closing is a manager plan-scope decision; route 1 verified not landable from this worktree, so route 2 (the plan's split) stands as the record (below) |
| B2 | `PLAN-p3-conv-owned-kv.md` restored to the committed text (the worktree copy had the AMENDMENT deleted); it matches HEAD, so there is no diff and nothing to commit for it (below) |
| nit: FIX-REPORT.md lacks a trailing newline | fixed - this file ends with one |

## B1 - the missing wiring: the closing is the manager's call; route 1 is not landable here, so the split stands

The review's single FIX-FIRST trigger: item 2's required wiring - "admission/resume call bind/unbind instead of
the device copy" - is missing and was deferred by the coder. `copy_to_slot`/`copy_from_slot`
(generate.cpp:18658/18711) are untouched and `ConvChunks::bind`/`unbind` have no caller in the tree. Re-verified
in this pass rather than taken on trust:

- **No conversation identity at the sites.** `generate.cpp` carries zero `conv_id`/`ConvId` (grep: 0 hits); the
  server's slot_conv/main_conv never reach the engine. `bind(slot, conv)` has no `conv` to take at those sites.
- **The serve-protocol change has no generator route in this tree.** `engines/qfn/serve/server.py` and
  `tools/saguaro/extract_qfn_engine.py` do not exist here; `serve/qfn_engine.py` is the source and is not
  hand-editable. A conversation identity the serve protocol carries therefore cannot be landed from this
  worktree by the sanctioned route.
- **Conversation-owned chunks do not exist.** The windows' chunks belong to the per-card slot budget
  (docs/design/kv-vram-elastic.md:208-211, §3.6 - "the windows of one card draw on that card's ONE budget and
  ONE give path"). Making them the conversation's is the budget/give-path rewiring plus ARCH 5.5's per-device
  gates and their tool (`tools/bench/vmm_remap_bench.cu`) - none in this tree, and REPORT-vmm-remap.md (the
  verdict the table's one remap row stands on) is not here either.

The review rules out a fabricated call site, and rewiring the budget/give path would break the feature-OFF
byte-identical guarantee the review requires (generate.cpp's whole-range diff is 17 added lines, 0 removed). So
**route 1 - land the two prerequisites and open the arm - is not landable from this worktree**; it needs those
prerequisites landed first, which is a plan of its own.

**Decision taken (route 2):** the plan's AMENDMENT - committed at HEAD (`834ae6ce5c`), now restored to the
worktree by B2 - stands as the authoritative record. Item 2 is split into **2-mechanism** (DONE, `97be6ac70f`:
the verdict table, the `binding` override, the start lines, the VmmWindow adapter - tested on CPU, data path
byte-identical) and **2-wiring** (NOT DONE: admission/resume call bind/unbind instead of the device copy; unbind
at slot teardown and at a slot's admission to ANOTHER conversation, never on a pause - Q8). **The arm stays
CLOSED by construction**: every admission/resume copies, no pause unbinds, and the load line is worded pending
(N1) so it promises nothing the build does not keep. `bind`/`unbind` have zero callers - the honest state,
recorded in the plan rather than only in the report's seam note.

2-wiring's entry conditions are carried in the amendment so they are not lost: both prerequisites above;
REPORT-p3-conv-owned-kv.md's open question 4 (which worktree carries the prerequisites) answered first; N3's
threading answer; N2's partially-mapped-window gap; N5's production signal (CB1's A/B must run the engine
standalone).

**What this means for the merge.** The brief's rule is binding - a required item missing or deferred by the
coder is FIX-FIRST whatever the reason given - so this pass does not and cannot mark conformance row 2a done,
and it does not re-defer it as if that closed anything. The closing is the manager's, by either route the review
names: **ratify the split** (2-wiring becomes a follow-up plan of its own with the carried entry conditions, and
this branch merges with the arm closed by construction), or **land the two prerequisites and open the arm** at
generate.cpp:18658/18711. Until one happens, 2-wiring is outstanding work, not a closed item. What this pass
does contribute is a consistent plan record (B2) so the manager's decision has a single authoritative text to
act on, and a re-verified tree (tests below) so the decision is made against a known-green state.

## B2 - the plan-text inconsistency: the committed text (with the AMENDMENT) is authoritative; worktree restored

`git status` had `PLAN-p3-conv-owned-kv.md` modified, unstaged - the worktree copy was the original 21-line plan
with the 44-line AMENDMENT section deleted; HEAD carries it (21 + 44 = 65 lines). The two states disagree on what
the plan requires, and the deletion is not in the reviewed range, so it changes no line of the code diff - but it
must be settled before any merge. Settled in favour of the committed text: the AMENDMENT is the record of the
2-mechanism/2-wiring split and of 2-wiring's entry conditions, and committing the deletion would erase that
record - the review's "strictly worse" branch, and exactly the unrecorded deferral the brief's rule targets.

So the worktree copy was restored to HEAD (`git restore PLAN-p3-conv-owned-kv.md`): it is now the 65-line
committed text, AMENDMENT present, ending with a newline (the worktree copy's missing trailing newline the review
noted is moot - the committed text has one). The restore makes the worktree match HEAD, so **there is no diff and
nothing to commit for B2** - the fix is the reconciliation itself, and `git status` is clean afterwards.

## nit - FIX-REPORT.md's trailing newline

The review's one nit: FIX-REPORT.md itself ended without a trailing newline. Fixed - this file ends with one.
(The related note that the worktree plan copy lacked a trailing newline is moot after B2's restore.)

## Test results (CPU-only, the plan's "Run ONLY" list, one module at a time)

Fresh configure (`scratch/fix-report-build`, `-DSAGUARO_BUILD_CONVERSATION_TESTS=ON`, rc 0), then one module at
a time:

| module | result |
|---|---|
| `conv_chunks_test` | **62 checks OK** |
| `overrides_test` | **31 checks OK** |
| `slot_binding_test` | **38 checks OK** |
| `vmm_grow_test` | **59 checks OK** |
| `vmm_grow_ownership_test` | **11 checks passed** |

All rc 0 - the round-2 review's counts matched exactly. This pass changes no compiled code (B1 is a decision, B2
is a plan-record restore, the nit is this file), so the numbers are unchanged from the review's re-run.
`vmm_test` is GPU-only (cuda_runtime.h + strata_engine, tests/core/vmm_test.cpp:6, CMakeLists.txt:1062-1063) -
NOT built, NOT run here; owed below. The engine's translation units were not recompiled under the CUDA toolkit in
this pass either; the link and the start lines on a real load remain the manager's check.

## GPU / Mac work owed to the manager (none run in this pass - no GPU, no engine, no nvidia-smi)

1. **`vmm_test`** on a VMM-capable card (the plan's Run-ONLY list names it; it self-skips with a line where the
   card has no virtual memory - the run should say which).
2. **The full `strata` link + the start lines on a real load** (CUDA/HIP): stderr should carry the override lines
   and `saguaro generate: K/V binding: remap - CUDA on Linux: ...; the remap arm's bind sites are not wired yet
   (2-wiring): the device copy moves every byte` (N1's wording); a `--settings-file` load should print the
   refusals instead of activating anything.
3. **The Metal engine build after round-1 B2** (macOS, metal-cpp): the link is the check; the load line should
   name Metal/copy with no pending note (slot_binding.cpp's Metal row is copy).
4. **CB1's A/B** (admission/resume ms, G1/G3) - still blocked by 2-wiring (the arm must open first), and per N5
   it must run the engine STANDALONE: every serve-spawned engine carries --settings-file and refuses
   SAGUARO_OVERRIDE (serve/server.py:12750, called at :12764; generate.cpp:3867).
5. **ARCH 20's remap verdict per backend/OS** (REPORT-vmm-remap.md; the tool tools/bench/vmm_remap_bench.cu is
   not in this tree): fills the HIP-on-Linux row and confirms the CUDA-on-Linux one the table prints (N8).
6. **The manager's B1 call**: ratify the split (2-wiring as a follow-up plan of its own, this branch merges with
   the arm closed by construction), or land the two prerequisites and open the arm at generate.cpp:18658/18711.
   Until one happens, the arm is closed by construction and the copy stands - by design, not by oversight. The
   plan-text decision (B2) is settled by this pass in favour of the committed text; the manager may still
   override.

## Constraints kept

No GPU, no engine run, no nvidia-smi. The plan's named CPU test modules run one at a time; builds and logs under
`scratch/` only (fix-report-build, fix-report-*.log). Relative paths only; nothing read, listed or written
outside the worktree. No sub-agents, no questions asked, no cd/cd .., no git stash, no pkill/pgrep -f.
serve/qfn_engine.py untouched (the generator route does not exist in this tree; no serve change was needed or
made). B2's restore produces no diff, so the only commit this pass is this report, added by named path; no
`git add -A`, no attribution lines.
