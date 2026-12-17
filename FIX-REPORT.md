# FIX-REPORT - p3-conv-owned-kv: the fixes for REVIEW-RESULT.md (round 3)

Base: `2fb8a719c7` (the round-3 review). Role: fix. This pass addresses the round-3 review's one nit (N-R3-1,
fixed in code) and its two blocking findings: B2 (the plan record) is repaired in the worktree, and B1 - the
FIX-FIRST trigger - is re-verified, documented and left with the manager exactly as the review itself requires:
the review accepts the coder's position as correct and puts the closing beyond the coder's discretion ("this
review does not ratify a scope change on the coder's behalf"). **No GPU anywhere:** no CUDA/HIP test binary run,
no engine run, no `nvidia-smi`; the plan's CPU test modules re-run one at a time in `scratch/build-qfn`
(rc 0 each). The card work is listed for the manager at the end.

| finding | what changed / why not |
|---|---|
| B1 (FIX-FIRST trigger) | no code change possible from this worktree - re-verified this round (below); the review itself leaves the closing to the manager: ratify the split (the plan's AMENDMENT is the record, and B2's repair gives it text to ratify again) or land the two prerequisites and open the arm |
| B2 (plan record) | `PLAN-p3-conv-owned-kv.md` restored to the committed text (`git restore`); the worktree had the AMENDMENT deleted again, uncommitted; the restore makes the worktree match HEAD, so there is no diff and nothing to commit for it - verified this round, not claimed from last round's word (below) |
| N-R3-1 (nit) | fixed - `b9c9badbce`: `release()` refuses `out == nullptr` before mutating, the same refusal `own()` makes for the same reason; header contract updated; conv_chunks_test block 6, 62 -> 75 checks OK |
| N5, N6, N8 (carried for the manager) | not changed - the review carries them for the manager (N5: a consequence to confirm, CB1 must run standalone; N6: the release gate's CFG-3 half the review assigns to the manager; N8: inert until the arm opens); none is cheap coder work inside this tree |

## B1 - the missing wiring: re-verified, and the closing stays the manager's call

The review's single FIX-FIRST trigger: item 2's required wiring - "admission/resume call bind/unbind instead of
the device copy" - is missing and deferred by the coder, for the third time. Re-verified in this pass rather than
taken on trust:

- `copy_to_slot`/`copy_from_slot` (generate.cpp:18658/18711) are untouched; generate.cpp's whole branch diff is
  the +17/-0 start block and two includes.
- `ConvChunks::bind`/`unbind` have zero callers: the only `.bind(` hits in generate.cpp are the unrelated
  `mtp.bind`/`dm.bind` draft-head calls (generate.cpp:7863, 12690, 12718, 12758, 29984).
- Prerequisite 1 - no conversation identity: `grep -c "ConvId\|conv_id" engines/qfn/src/program/generate.cpp`
  = 0; the serve-protocol change has no generator route here (`engines/qfn/serve/`,
  `tools/saguaro/extract_qfn_engine.py` - both verified absent; `serve/qfn_engine.py` is the source and is not
  hand-editable).
- Prerequisite 2 - conversation-owned chunks do not exist: the windows' chunks belong to the per-card slot
  budget (docs/design/kv-vram-elastic.md:208-211, §3.6); `tools/bench/vmm_remap_bench.cu` and
  REPORT-vmm-remap.md - both verified absent.

The review rules out a fabricated call site and an unverified budget rewiring (the latter would break the
feature-OFF byte-identical guarantee), and accepts that the coder "has now exhausted every legitimate route open
inside the worktree". The closing is therefore the manager's call, by either of the routes round 1 named:

1. **Ratify the split** - accept the plan's AMENDMENT (committed `834ae6ce5c`) as the plan of record and route
   2-wiring to a follow-up plan that lands the prerequisites. B2's repair below restores the amendment text to
   the worktree, so this route again has text to ratify.
2. **Land the prerequisites here and open the arm** - the conversation identity the serve protocol carries, and
   the conversation-owned chunk allocation with the budget/give-path rewiring plus ARCH 5.5's gates and
   self-test tool - which is a plan of its own, not landable from this tree.

Until one happens, 2-wiring is outstanding work, not a closed item, and the arm stays CLOSED by construction:
every admission/resume copies, no pause unbinds (Q8), and the load line is worded pending (N1) so it promises
nothing the build does not keep. This report does not mark row 2a done and does not re-defer it as closure.

## B2 - the plan record: restored to the committed text, verified this round

The review found the worktree's `PLAN-p3-conv-owned-kv.md` again carrying the AMENDMENT deleted, uncommitted
(`git status`: `M PLAN-p3-conv-owned-kv.md`; the diff removes the whole amendment block, committed-text lines
22-65), and found the round-2 FIX-REPORT's "restored ... no diff, nothing to commit" false of the tree as it
stands - either that restore never happened or the deletion was re-applied after the commit. From inside the
tree the two cannot be told apart; what matters is the tree as it stands now.

**What was done this round:** `git restore PLAN-p3-conv-owned-kv.md` - the committed text with the amendment is
authoritative, because the deletion erases the split's record (the review's strictly-worse branch) and B1's
route 2 has no text left to ratify without it. After the restore, `git status --short` is empty for the plan
and `git diff --stat PLAN-p3-conv-owned-kv.md` shows no change: the worktree matches HEAD, so there is no diff
and nothing to commit for it. That is verified state, not a carried claim: the review's B2 asked for exactly
this outcome ("the manager must restore the committed text or consciously commit the removal"), and the
conscious-commit removal is the worse of the two - the amendment is the record of what the plan required and of
the deferral. If the deletion is re-applied again after this pass, whoever does it is acting against the
committed record and the manager should know the branch's plan text is being edited out from under the review.

## N-R3-1 - fixed: release() refuses a caller that takes no out (`b9c9badbce`)

The nit: `ConvChunks::release` with `out == nullptr` unbound a holding slot, then moved the handles out only
`if (out != nullptr)`, un-charged and erased - with no `out` the physical chunk handles were destroyed with the
map entry and nobody could ever free them: the leak-trap shape `824b91d77c` fixed for `own()`, which applies
verbatim here ("the registry cannot free them, so a caller that takes no out cannot replace them").

The fix mirrors `own()`'s refusal exactly: `release()` returns false when `out == nullptr` and the part holds
handles, **before mutating anything** - the handles, their charge, the slot's binding and the window's maps all
stand. The unbind of a holding slot and the erase now happen only on the path that hands the handles back; the
uncharge count is taken before the move (it was read from `out` after the move before). The header's contract
gains the new false case. conv_chunks_test gains block 6 (thirteen checks: the refusal; the handles, charge,
slot binding and window maps standing - nothing mutated; then the release going through with the handles taken:
the handles coming back, the charge leaving, the slot unbound first, the window unmapped, the part gone):
62 -> 75 checks OK, rc 0. No caller changes - the registry has none (the arm is closed); the fix also means the
follow-up plan does NOT need to carry N-R3-1 as an entry condition any more: the trap is closed in source, and
the amendment's other entry conditions stand as written.

## Carried for the manager (unchanged from rounds 1-2)

- **N5 - production signal.** serve always passes `--settings-file` (serve/server.py:12750, called at :12764
  before every spawn), so every serve-spawned engine refuses `SAGUARO_OVERRIDE`; CB1's A/B must run standalone,
  or CFG-3 needs a different production signal.
- **N6 - the release gate's half of CFG-3.** `tools/release_gate.py` / `tools/config_names.py` still carry no
  override check; `binding` should join the reviewed-names CSV as an experiment row with its 1.5 expiry.
- **N8 - the table's one remap row** (CUDA-on-Linux, slot_binding.cpp:38) stands on REPORT-vmm-remap.md, which
  is not in this tree; inert until the arm opens, and the HIP-on-Linux row is copy pending the same report.
- **B1's closing route** and the plan-text decision (restore vs commit the removal - this pass restored).

## Test results (this pass, CPU-only, one module at a time, scratch/build-qfn)

| module | result |
|---|---|
| `conv_chunks_test` | **75 checks OK**, rc 0 (62 + 13 from N-R3-1's block 6) |
| `overrides_test` | **31 checks OK**, rc 0 |
| `slot_binding_test` | **38 checks OK**, rc 0 |
| `vmm_grow_test` | **59 checks OK**, rc 0 |
| `vmm_grow_ownership_test` | **11 checks passed**, rc 0 |

Logs under `scratch/` (fix3-build.log, fix3-*.log). `vmm_test` is the GPU module - not built, not run here.

## GPU / Mac work owed to the manager (none run in this pass - no GPU, no engine, no nvidia-smi)

1. **`vmm_test`** on a VMM-capable card (it includes `cuda_runtime.h` and links `strata_engine`; the plan names
   it, the run constraints forbid it here).
2. **The full `strata` link + the start lines on a real load**: stderr should carry the K/V binding line with
   N1's pending wording (and the override lines when `SAGUARO_OVERRIDE` is set); a `--settings-file` load prints
   the refusals instead of activating anything.
3. **The Metal build** after the round-1 B2 link fix (metal/CMakeLists.txt:126-128) - the Mac link is the check.
4. **CB1's A/B** (admission/resume ms, G1/G3): `binding=copy` against the verdict in one load - blocked by
   2-wiring (B1), and standalone per N5.
5. **ARCH 20's per-backend/OS verdicts** (REPORT-vmm-remap.md): fills the HIP-on-Linux row, confirms the
   CUDA-on-Linux one.
6. **The manager's B1 call** - ratify the split (the amendment text is back in the worktree, B2) or land the
   prerequisites and open the arm.

## Run constraints kept

CPU-only throughout: no GPU, no engine, no `nvidia-smi`, no CUDA/HIP test binary. Worktree-contained: relative
paths only, nothing outside the worktree read, listed or written. `scratch/` for the build and logs. The plan's
test modules run one at a time. No sub-agents; no questions asked; no `cd`, no `cd ..`, no `git stash`; named-
path commits (`git add` of the three changed files, then this report), no `git add -A`; no attribution lines.
