# FIX-REPORT - p3-conv-owned-kv: the fixes for REVIEW-RESULT.md (round 4)

Base: `8567a36a0c` (the round-4 review). Role: fix. This pass addresses the round-4 review's findings: B1 - the
FIX-FIRST trigger - is re-verified and stays with the manager exactly as the review itself requires ("the review
does not ratify a scope change on the coder's behalf"; the closing is the manager's call by either named route),
and B2 (the plan record, third occurrence) is repaired in the worktree, with this round adding what was missing
before: the in-tree and in-config causes of the recurring deletion are checked and ruled out, so what re-applies
it lives outside the worktree. The one non-blocking detail the review names (an incomplete line-list inside an
old commit message) is recorded, not editable. **No GPU anywhere:** no CUDA/HIP test binary run, no engine run,
no `nvidia-smi`; the plan's CPU test modules re-run one at a time in `scratch/build-qfn` (rc 0 each). The card
work is listed for the manager at the end.

| finding | what changed / why not |
|---|---|
| B1 (FIX-FIRST trigger, fourth round) | no code change possible from this worktree - re-verified this round rather than taken on trust (below); the closing stays the manager's call: ratify the split (the plan's AMENDMENT is the record) or land the two prerequisites and open the arm |
| B2 (plan record, third occurrence) | `PLAN-p3-conv-owned-kv.md` restored to the committed text (`git restore`); the worktree had the AMENDMENT deleted again, uncommitted; the restore makes the worktree match HEAD, so there is no diff and nothing to commit for it - verified this round, not claimed from last round's word (below). New this round: every in-tree and in-config cause checked and ruled out |
| N-R3-1 (nit, round 3) | nothing to do - already closed by `b9c9badbce` and verified CLOSED by the round-4 review itself |
| review's one non-blocking detail | `1f1d97d5df`'s commit message lists five `.bind(` line numbers in generate.cpp where there are eight (`:30381`, `:30390`, `:30403` missing) - not fixable: editing a published commit message means rewriting history, which is ruled out; the substance holds (all eight are draft-head binds, zero ConvChunks callers), recorded here so the record is complete |
| N5 / N6 / N8 (carried) | unchanged, per the review's own disposition: N5 is a consequence to confirm (CB1 standalone), N6's release-gate half is assigned to the manager (changing `tools/release_gate.py` / `tools/config_names.py` semantics without the reviewed process would be guessing), N8 is inert until the arm opens and the HIP row stands pending REPORT-vmm-remap.md |

## B1 - re-verified this round, not taken on trust

Every fact the deferral rests on was re-checked in source before writing this report:

- `git diff bcd95ddcbc..HEAD --stat` on generate.cpp: **+17/-0** - the whole branch diff for the file is the two
  includes and the start block; `copy_to_slot` (generate.cpp:18658) and `copy_from_slot` (:18711) are untouched.
- `ConvChunks::bind` / `unbind` have **zero callers**: the eight `.bind(` hits in generate.cpp (:7863, :12690,
  :12718, :29984, :30381, :30390, :30403, plus the `mtp.bind` at :12690's line) are all draft-head binds
  (`mtp.bind` / `dm.bind` / `df2.bind`); `registry()` is referenced only at the start block (:3868).
- **No conversation identity**: `grep -c "ConvId\|conv_id" engines/qfn/src/program/generate.cpp` = 0.
- **The serve-protocol route is absent**: `engines/qfn/serve/`, `tools/saguaro/extract_qfn_engine.py`,
  `tools/bench/vmm_remap_bench.cu` and `REPORT-vmm-remap.md` all verified absent from this tree.
- **New this round - the serve side, checked directly**: the engine reads `GEN <max_new> <ids>` lines and per-
  request sampling rides only the engine's own spelling keys (`temperature=F top_p=F top_k=N seed=N`,
  serve/qfn_engine.py:1051-1057); `_conv_id` is read by the server for its own figures only
  (serve/qfn_engine.py:2558, :2621, :3203) and is **never forwarded to the engine** - so there is no
  conversation identity at the engine's call sites even in principle through today's protocol. And the route to
  change that is doubly closed: `serve/qfn_engine.py`'s own header says "This file is the source: edit it
  directly", while the run brief forbids hand-editing it and names the generator route
  (`engines/qfn/serve/server.py` + `tools/saguaro/extract_qfn_engine.py`) - neither of which exists in this tree.
- **Prerequisite 2 still absent**: conversation-owned chunks do not exist; the windows' chunks belong to the
  per-card slot budget (docs/design/kv-vram-elastic.md:208-211, §3.6), and rewiring the budget/give path plus
  ARCH 5.5's per-device gates and their tool is a plan of its own (REPORT-p3-conv-owned-kv.md's open question 4).

So the coder's position stands for the fifth time, and the review itself accepts it. A fabricated call site and
an unverified budget rewiring are both ruled out (the latter would break the feature-OFF byte-identical
guarantee). **To the manager: ratify the split - the plan's AMENDMENT is the record, and B2's repair gives it
text to ratify - or land the two prerequisites and open the arm.** Until one happens, 2-wiring stays outstanding
work, not a closed item, and the arm stays CLOSED by construction (every admission/resume copies, no pause
unbinds, the load line worded pending). This report does not mark row 2a done.

## B2 - restored, and the in-tree causes ruled out this round

The worktree's `PLAN-p3-conv-owned-kv.md` again carried the AMENDMENT deleted, uncommitted (`git status`:
`M PLAN-p3-conv-owned-kv.md`; the deletion removes the whole amendment block). Repaired with `git restore` -
the committed text with the amendment is authoritative, because the deletion erases the split's record (the
review's strictly-worse branch) and B1's route "ratify the split" has no text to ratify without it. Verified
this round, not carried from last round's word: after the restore `git status --short` is empty for the plan,
`git diff --stat` shows no change (the worktree matches HEAD, so there is nothing to commit for it), the
AMENDMENT is present in the worktree text, and the file ends with a newline. Re-checked at commit time: still
restored, still no diff.

What was new this round - the review asked the manager to find what keeps re-applying the deletion rather than
restore a fourth time, so this pass checked every cause that lives inside the worktree or in git's own config,
and all are ruled out:

- **Hooks**: none active - the hook path holds only `*.sample` files; no `core.hooksPath` override.
- **Filters**: no `clean`/`smudge`/`textconv` filter configured (`git config --get-regexp 'filter\.'` empty).
- **fsmonitor / attributes**: no `core.fsmonitor`, no `core.attributesFile`, and `git check-attr -a` on the plan
  shows no attributes.
- **In-tree scripts**: nothing under `tools/`, `serve/`, or the top-level build scripts references
  `PLAN-p3-conv-owned-kv.md` or `AMENDMENT` (grep over the tree's scripts: no hits).

Nothing inside the worktree re-applies the deletion, and the deletion has now recurred three times across rounds
that each restored it - so whatever re-applies it runs outside the worktree (the manager's harness or another
process on this branch). The manager should look outside the tree; from inside it cannot be seen.

## The review's non-blocking detail - recorded, not editable

The round-4 review notes one incomplete detail, non-blocking: `1f1d97d5df`'s commit message lists five `.bind(`
line numbers in generate.cpp where there are eight (`:30381`, `:30390`, `:30403` missing from the list). Fixing
a published commit message means rewriting history, which is ruled out; the substance holds - all eight are
draft-head binds, and the point of the list (zero ConvChunks callers) is unaffected. Recorded here so the record
is complete.

## N5 / N6 / N8 - unchanged, per the review's own disposition

- **N5 (production signal)**: a consequence to confirm, not a bug - serve always passes `--settings-file`
  (serve/server.py:12750, called at :12764 before every spawn; re-verified by the review this round), so
  CB1's A/B must run standalone or CFG-3 needs a different production signal. Carried in the AMENDMENT.
- **N6 (the release gate's half of CFG-3)**: the review assigns it to the manager; adding `binding` to the
  reviewed-names CSV and an override check to `tools/release_gate.py` / `tools/config_names.py` without the
  reviewed process would be guessing at semantics this branch does not own.
- **N8 (the table's one remap row)**: inert until the arm opens; the HIP-on-Linux row stands pending
  REPORT-vmm-remap.md, which is not in this tree.

## Tests - CPU-only, the plan's modules one at a time

Incremental rebuild of the CPU configuration under `scratch/build-qfn` (rc 0; the binaries were already current
with HEAD's sources - no compiled code changed this pass, only the plan's text was restored). The plan's five
CPU modules, run one at a time, logs under `scratch/fix4-*.log`:

| module | result |
|---|---|
| `conv_chunks_test` | **75 checks OK**, rc 0 |
| `overrides_test` | **31 checks OK**, rc 0 |
| `slot_binding_test` | **38 checks OK**, rc 0 |
| `vmm_grow_test` | **59 checks OK**, rc 0 |
| `vmm_grow_ownership_test` | **11 checks passed**, rc 0 |

Counts match the round-4 review's re-run to the digit. `tools/gen_env_switch_table.py --check` was not re-run:
this pass changes no Python and regenerates nothing (the review re-ran it green against the same tree).

## GPU / Mac work owed to the manager (none run here - no GPU, no engine, no nvidia-smi)

1. **`vmm_test`** on a VMM-capable card (it includes `cuda_runtime.h` and links `strata_engine`; the plan names
   it, the run constraints forbid it here - it skips itself with a line where the card has no virtual memory).
2. **The full `strata` link + the start lines on a real load**: stderr should carry the K/V binding line with
   N1's pending wording (and the override lines when `SAGUARO_OVERRIDE` is set); a `--settings-file` load prints
   the refusals instead of activating anything. Only objects were compiled in this worktree.
3. **The Metal build** after the round-1 B2 link fix (metal/CMakeLists.txt:126-128) - the Mac link is the check.
4. **CB1's A/B** (admission/resume ms, G1/G3): `binding=copy` against the verdict in one load - blocked by
   2-wiring (B1), and standalone per N5.
5. **ARCH 20's per-backend/OS verdicts** (REPORT-vmm-remap.md): fills the HIP-on-Linux row, confirms the
   CUDA-on-Linux one.
6. **The manager's B1 call** (ratify the split / land the prerequisites), the **B2 plan-text decision**, and
   finding **what keeps re-deleting the amendment** - this round ruled out every in-tree and in-config cause, so
   it lives outside the worktree.

## Run constraints kept

No GPU, no engine, no `nvidia-smi`, no CUDA/HIP test binary; worktree-contained (relative paths only; nothing
outside the worktree read, listed or written); `scratch/` for the build and logs; no sub-agents; no questions
asked; no `cd`, no `cd ..`, no `git stash`; named-path commits, no `git add -A`; no attribution lines; this
file ends with a newline.
