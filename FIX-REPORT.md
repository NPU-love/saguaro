# FIX-REPORT - p3-conv-owned-kv: the fixes for REVIEW-RESULT.md (round 5)

Base: `cced68c74d` (the round-5 review). Role: fix. This pass addresses the round-5 review's findings: the one
code change the review offers a route to (N-R5-1, the registry's `own()` not guarding a bound conversation) is
made, tested and committed (`0d97e0b40b`); B1 (the FIX-FIRST trigger) is re-verified and stays with the manager
exactly as the review itself requires - the review accepts the coder's position as correct for the fifth time and
puts the closing beyond the coder's discretion (ratify the split, or land the prerequisites and open the arm);
B2 (the plan record, fourth occurrence) is repaired in the worktree again, with the review's own conclusion that
the re-application runs outside the worktree standing. **No GPU anywhere:** no CUDA/HIP test binary run, no
engine run, no `nvidia-smi`; the plan's CPU test modules re-run one at a time in `scratch/build-qfn` (rc 0
each). The card work is listed for the manager at the end.

| finding | what changed / why not |
|---|---|
| B1 (FIX-FIRST trigger, fifth round) | no code change possible from this worktree - re-verified this round rather than taken on trust (below); the review itself accepts the deferral as correct and names the closing as the manager's call: ratify the split (the plan's AMENDMENT is the record, restored - see B2) or land the two prerequisites and open the arm |
| B2 (plan record, fourth occurrence) | `PLAN-p3-conv-owned-kv.md` restored to the committed text (`git restore`): the worktree carried the AMENDMENT deleted again, uncommitted, after the round-4 FIX-REPORT's verified restore - which confirms the round-4/round-5 conclusion that whatever re-applies the deletion runs outside the worktree; the restore makes the worktree match HEAD, so there is no diff and nothing to commit for it (verified below). The manager must find the external process; from inside the tree it cannot be seen or stopped |
| N-R5-1 (nit, round 5) | **fixed - `0d97e0b40b`**: `own()` now unbinds a slot that shows the conversation before any handle moves, the ordering `release()` already used; the header's contract gains the sentence; conv_chunks_test gains block 7 (thirteen checks), 75 -> 88 checks OK |
| N5 (carried) | unchanged, per the review's own disposition: a consequence of CFG-3's production refusal (serve always passes `--settings-file`, serve/server.py:12750/:12764), not a defect to fix here - CB1's A/B must run standalone |
| N6 (carried) | not changed, and checked this round rather than assumed: `tools/release_gate.py` and `tools/config_names.py` exist in this tree but carry no override concept at all (no `SAGUARO_OVERRIDE` / "override" / "reviewed" mention in either; `config_names.py` is the run-configs name family), and the "reviewed-names CSV" the finding asks `binding` to join exists nowhere in the tree (no `*.csv` under the repo, no reference to such a list in `tools/` or `docs/`). Adding `binding` as an experiment row would mean inventing the mechanism the finding presumes - guessing, which the review's own disposition (the release gate's half is the manager's) and the round-2/3/4 FIX-REPORTs' position both rule out; recorded for the manager with the tree facts above |
| N8 (carried) | unchanged: the table's one remap row (CUDA-on-Linux, slot_binding.cpp:38) and the pending HIP-on-Linux row stand on REPORT-vmm-remap.md, verified absent from this tree again this round; inert until the arm opens |

## B1 - re-verified this round, not taken on trust

Every fact the deferral rests on was re-checked in source before writing this report:

- `git diff bcd95ddcbc..HEAD --stat` on generate.cpp: **+17/-0** - the whole branch diff for the file is the two
  includes and the start block; `copy_to_slot` (generate.cpp:18658) and `copy_from_slot` (:18708) are untouched.
- `ConvChunks::bind` / `unbind` have **zero callers**: the `.bind(` hits in generate.cpp (:7863, :12690, :12718,
  :12758, :29984, :30381, :30390, :30403) are all draft-head binds (`mtp.bind` / `dm.bind` / `df2.bind`);
  `registry()` is referenced only at the start block (:3868).
- **No conversation identity**: `grep -c "ConvId\|conv_id" engines/qfn/src/program/generate.cpp` = 0; the round-4
  FIX-REPORT's serve-side check stands (the engine's GEN lines carry only its own sampling keys,
  serve/qfn_engine.py:1051-1057; `_conv_id` is read server-side only, :2558/:2621/:3203, never forwarded) and
  serve/qfn_engine.py is not in this round's change set.
- **The prerequisites are still absent**: `engines/qfn/serve/`, `tools/saguaro/extract_qfn_engine.py`,
  `tools/bench/vmm_remap_bench.cu` and `REPORT-vmm-remap.md` all verified absent from this tree again this round.

The review accepts the coder's position as correct and states plainly that no merge verdict is available until
the manager acts, so the closing stays the manager's call by either named route: ratify the split (the plan's
AMENDMENT is the record - and B2's repair gives it text to ratify), or land the two prerequisites (conversation
identity through the protocol; conversation-owned chunks against the per-card slot budget,
docs/design/kv-vram-elastic.md:208-211 §3.6) and open the arm at the two sites. This report does not mark row
2a done and the arm stays CLOSED by construction; the N-R5-1 fix below does not change that (the registry still
has zero callers - the arm is still closed, the trap is just closed in source for when it opens).

## B2 - restored again; the cause is outside the worktree (fourth occurrence)

The worktree's copy of the plan again carried the AMENDMENT deleted, uncommitted (`git status`:
`M PLAN-p3-conv-owned-kv.md`, a 44-line deletion) after the round-4 FIX-REPORT verified the restore and after
the round-5 review left it exactly as found. This pass restored it with `git restore PLAN-p3-conv-owned-kv.md`
and verified: `git status --short` is empty for the plan, the worktree matches HEAD (no diff, nothing to commit
for it), the AMENDMENT text is present and the file ends with a newline. Nothing in this pass touched the plan
before the restore, so the deletion was re-applied by the external process between the review's pass and this
one - the fourth occurrence, and the review's conclusion stands: the manager must find it (the manager's harness
or another process on the branch); from inside the worktree - no active hooks, no `core.hooksPath`, no
`core.fsmonitor`, no `core.attributesFile`, no `filter.*`, no attributes on the plan, nothing under `tools/`,
`serve/` or the top-level scripts referencing the plan, all verified in rounds 4 and 5 - it cannot be seen or
stopped. Until then expect the deletion to come back after every pass that ends with a clean tree.

## N-R5-1 - fixed: `own()` unbinds a holding slot before the handles move (`0d97e0b40b`)

The review's observation: `release()` unbinds a holding slot first (conv_chunks.cpp:51-52) but `own()` did not,
so re-owning a conversation a slot currently shows would move the handles while the slot's window still maps the
OLD physical chunks (a stale mapping), and `unbind_locked` unmaps by the conversation's CURRENT chunk count
(conv_chunks.cpp:109-111), not the count at bind time - a re-own between bind and unbind would unmap a different
number of window slots than were mapped. The fix mirrors the ordering `release()` already uses, so the 2-wiring
plan inherits one rule instead of reopening a second:

- `own()` (conv_chunks.cpp): after the N4 refusal check (a re-own that would drop un-taken handles still refuses
  BEFORE mutating anything - the refusal runs before any unbind, so a refused re-own changes nothing, not even
  the binding), the conversation's holding slot is unbound (`unbind_locked` before any handle moves, so it
  unmaps exactly what bind mapped - the count mismatch is closed by the same ordering), then the old handles are
  handed back and the charge moves. The header's contract gains the ordering sentence (conv_chunks.hpp).
- `conv_chunks_test` block 7 (thirteen checks): bind; the N4 refusal while bound leaves the slot bound, the
  window mapped and nothing unbound; the re-own going through with the old handles taken - the slot unbound
  first, the window unmapped exactly the 3 chunks bind mapped (three unmap ops, not the new count), the old
  handles back, the conversation holding the new 4, the charge moving with them counted once (MEM-6), the
  idempotent unbind unmapping nothing more. **75 -> 88 checks OK**, rc 0.

Zero callers change (the registry has none; the arm is closed). No behavior of any shipped path moves: the
feature-OFF data path is untouched (generate.cpp's diff stays +17/-0, all start block).

## Tests (this pass, CPU-only, one module at a time, scratch/build-qfn)

| module | result |
|---|---|
| `conv_chunks_test` | **88 checks OK**, rc 0 (75 -> 88: block 7's thirteen) |
| `overrides_test` | **31 checks OK**, rc 0 |
| `slot_binding_test` | **38 checks OK**, rc 0 |
| `vmm_grow_test` | **59 checks OK**, rc 0 |
| `vmm_grow_ownership_test` | **11 checks passed**, rc 0 |

Logs: `scratch/fix5-build.log`, `scratch/fix5-build2.log`, `scratch/fix5-*.log`. `tools/gen_env_switch_table.py
--check` not re-run: no Python changed this pass (the review re-ran it green against the same tree).

## GPU / Mac work owed to the manager (none run here - no GPU, no engine, no nvidia-smi)

1. **`vmm_test`** on a VMM-capable card (the plan names it; it includes `cuda_runtime.h` and links
   `strata_engine`; it skips itself with a line where the card has no virtual memory).
2. **The full `strata` link + the start lines on a real load**: stderr should carry the K/V binding line with
   N1's pending wording (and the override lines when `SAGUARO_OVERRIDE` is set); a `--settings-file` load prints
   the refusals instead of activating anything.
3. **The Metal build** after the round-1 B2 link fix (metal/CMakeLists.txt:126-128) - the Mac link is the check.
4. **CB1's A/B** (admission/resume ms, G1/G3): `binding=copy` against the verdict in one load - blocked by
   2-wiring (B1), and standalone per N5.
5. **ARCH 20's per-backend/OS verdicts** (REPORT-vmm-remap.md): fills the HIP-on-Linux row, confirms the
   CUDA-on-Linux one.
6. **The manager's B1 call** (ratify the split / land the prerequisites), the **B2 plan-text decision**
   (restore vs commit the removal) and finding **the external process that keeps re-deleting the amendment**
   (fourth occurrence - it runs outside the worktree; see B2 above).

Rules checked: MEM-6, LIFE-I1, LIFE-I2, SCHED-3, PERF-7, CFG-2, CFG-3 (spec at ref/SPEC-saguaro.md;
plans/arch-next/ absent from this worktree).

Constraints kept: worktree-contained (relative paths only; nothing outside read, listed or written); `scratch/`
for the build and logs; the plan's CPU test modules one at a time; no GPU, no engine, no `nvidia-smi`; no
sub-agents; no questions asked; no `cd`, no `cd ..`, no `git stash`; named-path add for every commit, no
`git add -A`; no attribution lines; every file written ends with a newline.
