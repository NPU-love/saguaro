# REPORT-root-ckpt-batch.md - the batch admission's root checkpoint (1.3.11, issue #26)

Task: `PLAN-root-ckpt-batch.md` (role: coder). Base: `2b17107757` (Saguaro 1.3.11-rc1), branch
`saguaro/q1-root-ckpt-batch`. Done unattended, CPU only - no GPU built or run, no engine, no nvidia-smi.

## What changed

The 1.3.10 root-checkpoint fix (Strata #9729: the root is the end of the run of leading same-role turns,
`SAGUARO_CACHE_ROOT_RUN`) ran on the **solo prompt path only**. The server sends every request through a
batch slot - even at `--parallel 1` - and the batch admission's prompt read saved **no root checkpoint at
all**: its one system-prompt checkpoint was the message boundary's (`message_checkpoint_boundary`, floor
8,192 tokens), and the batch turn checkpoint lands at the segment encoder's trailing generation-prompt turn -
AFTER the user question - so it is not a prefix of the next new chat either. A client whose system prompt is
under 8,192 tokens (the reporter's 6.3K: header + 3 tools + client system) got "0 reused" on every new chat
and re-read the whole system prompt each time (`ref/issue-26.md`).

The fix, ported as-is from the solo path:

- **One shared helper**: `root_scan` (root_boundary.hpp) - the solo path's inline read-side scan as one
  function: the caller's `SAGUARO_CACHE_ROOT_RUN` picks `leading_run_end` (on, default) or the first-boundary
  scan (=0, the pre-#9729 semantics); the position is kept only at or past `--prompt-cache-root` (default
  2,048) below the request's last boundary. The solo path's inline lines became the call - same semantics,
  line for line.
- **The batch admission computes it** (`adm_prepare`): `root_at` for a read that starts at token 0
  (`resume == 0`), below the turn cut, with the same switch and floor. The grid's positions exclude `root_at`
  as they exclude `msg_at` / `turn_at`.
- **Both batch read paths save it and the slot keeps it**:
  - path A (the reader thread): a root block before the message block, mirroring the solo cuts'
    root-before-message order (a message boundary the root's cut has passed is skipped, there and here);
    per-stage `checkpoint_save` with the #3350 survivable-failure rule; the stop path (G10) keeps it like the
    message / turn ones (`keep_stopped_read` / `adm_keep_checkpoints` carry a root now, all four callers);
    completion pushes it into the slot's checks.
  - path B (`SAGUARO_SLOT_ADMIT_MULTI`, the pieces): a piece ends at `root_at` (before the message cut),
    each stage saves its part via the piece's `on_stage_chunk` (registered before the message one),
    `finish()` assembles it into `sl.checks` the way the message / turn ones are assembled.
- **No retention change**: `checkpoint_at`'s `root_length` (conv_cache.hpp) already reads the same switch, so
  the root the admission saves is the position retention pins (`root_length == root_scan` in the test). The
  8,192 message-boundary floor is untouched. The fast lane (`fl_take`) saves no checkpoints - nothing to port.
  `slot_grid_settle` is unchanged.

## Files

- `engines/qfn/include/strata/program/root_boundary.hpp` - `root_scan` added after `leading_run_end`
  (header-only, pure).
- `engines/qfn/src/program/generate.cpp` - the solo scan is the `root_scan` call (:28145-28156); `AdmJob`
  root fields (:21245-21251); `adm_prepare`'s `root_at` (:22128-22141) and the grid exclusion (:22159);
  `keep_stopped_read` / `adm_keep_checkpoints` carry the root (:21441, :21481); path A's save / stop /
  completion (:22509-22539, :22663, :22761); path B's `make_piece` callback (:23361), `queue_pieces` init +
  cut (:23463, :23479), `br_feed` / `cy_feed` cuts (:23717, :23753), the `cy_on` first-feed init (:23885),
  `finish()`'s assembly and push (:23592, :23626).
- `engines/qfn/src/program/root_batch_test.cpp` (new) + its target in `engines/qfn/CMakeLists.txt`.
- `CHANGELOG.md` - the 1.3.11 bullet (appended after the peer-device bullet, house order).

Commits, one per step: `6b5eacd60a` (engine), `2eeb1a8ad4` (test + CMake), `236db76e5e` (CHANGELOG), this
report's commit. No `serve/`, `tools/saguaro/` or other file touched - the generator is absent from this tree
and the fix is engine-internal, so the server needs no change.

## Tests run (CPU only, one at a time, from `engines/qfn/`, `g++ -std=c++20 -Wall -Wextra -Iinclude`)

- `root_boundary_test`: 17 checks OK, rc 0 (the shared helper did not move `leading_run_end`).
- `conv_cache_test`: PASS, rc 0 (the retention policy the pin agreement rests on, unchanged).
- `root_batch_test` (new): 20 checks OK, rc 0. It runs the batch admission's position arithmetic exactly as
  `adm_prepare` computes it (`admit_turn_cut`, `message_checkpoint_boundary`, `root_scan`,
  `root_length`/`root_index`) over the reporter's shapes:
  - the 6.3K chat: the turn cut at the generation-prompt turn (6,320, after the question), the message
    boundary -1 under the floor, the root at the run's end (6,300) - the same position retention pins;
  - the second new chat: `admit_reuse::pick` continues from the root (the whole 6,300-token system prompt
    reused); today's chain (turn checkpoint only) reuses 0 - the reported "0 reused", pinned as the
    regression;
  - `SAGUARO_CACHE_ROOT_RUN=0`: the 6.3K chat saves nothing (first boundary 600 < the 2,048 floor - exactly
    today's batch path); past the floor the switch keeps its solo semantics (=0 the first boundary 2,100, =1
    the run's end 2,600);
  - past the floor the message boundary is untouched: the 10K row's checkpoint is the same position as the
    root now; a returning conversation re-read from 0 names the root (8,300) and the message boundary
    (8,450) apart - both saved, root first; the folded shape (one leading system turn) is unaffected; the
    caller's gates (no read from 0, no turn cut, `--prompt-cache-root 0`) save no root.
- `generate.cpp` syntax: `g++ -std=c++20 -fsyntax-only -Wall -Wextra -DSTRATA_VERSION=...` over the real CUDA
  13.1 headers (`/usr/local/cuda/include` as the compiler's include path) + the engine's include path:
  **0 errors**; the 2 warnings are pre-existing and untouched by this diff (`p2p_ok` set-but-unused at
  :12353, documented in an earlier commit; a `-Waddress` at :19062). Logs: `scratch/synchk*.txt`.

## Open questions / owed to the manager (GPU - not run here)

1. **The card check** (`bench/card-1310/`'s `cache-root-run` arm's shape): the reporter's three new chats
   (6.3K system prompt + 3 tools) at `--parallel 8` and `--parallel 1` - chats 2/3 should show "N reused"
   ~= the system prompt's length where they showed 0 - and the 10K row's reuse kept (~9,980 as before). The
   speed arm: `SAGUARO_CACHE_ROOT_RUN` off must be byte-identical to 1.3.11-rc1's behaviour (on the 6.3K
   prompt it saves nothing), on must show the saved re-read in chats 2/3's TTFT.
2. **Settle-off and continuations** (pre-existing rule, unchanged): with both grid knobs off (default)
   `slot_grid_settle_off` keeps ONE deepest old point per settle - after a continuation read (resume > 0) on
   a slot, that slot's chain keeps its deeper turn checkpoint and the shared root leaves it, so a LATER new
   chat routed to that same slot re-reads. The reporter's scenario is covered (each new chat lands on a slot
   whose chain holds a root; `pick_slot` prefers the holder), but a single-slot server alternating
   continuations and new chats loses the root on each continuation's settle - the card check's single-slot arm
   would show it. Lowering the settle rule to always keep the root is a separate decision (the knobs' own
   rules bound theirs).
3. **The 10K row's checkpoint changes kind**: at the message-boundary position the root and the message
   boundary coincide; the read now saves it as the root (the message block's cut has passed - the solo
   path's cuts skip rule, same here), so that row's checkpoint is retention-PINNED (root) instead of
   tail-evictable (`msg_tail`). Reuse is unchanged; eviction behaviour for that row improves. Noted for the
   reviewer, no action owed.
4. The CHANGELOG's card-effect sentence ("not yet measured") stands until item 1 runs.

## Deviation (disclosed)

The plan's last line says "REPORT-root-ckpt-batch.md untracked"; the task instruction says to write it
"and commit it". The instruction wins (same course as int-1311b's report, whose deviation was reviewed and
accepted): the report is committed, force-added past the shared `info/exclude` that names it
(`/data/llm/maya/.git/info/exclude:1637` - the house way, per int-1311b's report commit).

## Rules checked

Relative paths only (no `cd`; the test builds ran with the shell's working directory at `engines/qfn/`);
no `git stash`, no `pkill -f`/`pgrep -f`; no sub-agents; no questions asked; scratch only under `scratch/`;
no GPU work (the CUDA toolkit was used as the compiler's include path for the syntax check only); the
plan-named test modules only, one at a time; `git add` named files per commit (never `-A`); no
Co-Authored-By / Claude-Session / Assisted-by lines.