# REPORT-slot-picture-saves

**Plan:** `PLAN-slot-picture-saves.md` (base `saguaro/q1-rel-137`, v1.3.7-rc1, `da6bf91c61`). 1.3.7 release blocker.
**Branch:** `saguaro/q1-rel-137`.  **Commits:** `2b2a634c54` (the fix), `b32b7327ae` (the test).

## The failure

mortar's rc1 gate, restart-saves / vision-smoke `disk` step: turn 1 (a picture + "digits" -> '42'), then restart ->
"NO read-back line". The 1811-token picture conversation ran in slot 1; the exit save flushed only slot 0's 43-token
text conversation ("the live conversation (0 tokens) none; 0 batch slot(s) to write, 1 on disk already") - the picture
slot was skipped, so nothing was on disk to read back. In 1.3.6 the same conversation was the MAIN context's ("the live
conversation (1811 tokens) on disk from its turn save") and came back ("restored 1811 tokens (live)").

## Cause

solo-loop-removal (int-137a) reads pictures straight into their slot. Every slot save path either skipped the slot or
dropped its pictures (`engines/qfn/src/program/generate.cpp`):

- exit save (~28887): `if (!sl.cached || sl.active || ... || sl.img) continue;` - a picture slot was skipped.
- slot turn save (`persist_slot`, ~19200): `turn_capture(ParkFrom{sl.ids, no_imgs, ...})` - the slot's pictures were
  not passed.
- `sl.cached = ... && !sl.img` (~17908) and the admit path (~28399): a picture slot was never "cached", so `turn_tick`
  / park never saw it.

The main context's path (QFN is the reference) saves pictures: `turn_capture(ParkFrom{live, live_imgs, ...})`, and its
restore matches by tokens AND picture hashes. The fix ports that to slots.

## What changed

**`engines/qfn/src/program/generate.cpp`** (commit `2b2a634c54`):

1. `BSlot` now keeps its conversation's picture keys - `std::vector<ImgKey> imgs` (what the main context keeps as
   `live_imgs`). Set when a picture is read into the slot (`adm_admit`: `sl.imgs = j.imgs`, ~21638; the admit path:
   `sl.imgs = live_imgs`, ~28399) and cleared when the slot is released (`slot_end`'s `!keep`, `keep_stopped_read`).
2. The slot's saves carry the keys: `persist_slot` passes `sl.imgs` to `turn_capture` / `park_body` (and to the
   `already_saved` check) in place of the old `no_imgs` (~19200).
3. The SAVE paths' `sl.img` skips are dropped - the `sl.cached` computation (~17908), `turn_tick` (~23429), the exit
   save (~28887) and the `persist_slot` others list (~19150) - so a picture slot is saved like any other. Every REUSE
   path still refuses a picture slot by tokens alone (the slot-source scan ~24856, `adm_deepest_slot`, `adm_held`, the
   fast lane and `slot_solo` keep their `!sl.img` guards): two different pictures share the placeholder tokens, so a
   picture conversation comes back only through the hash-checked restore, as the main's does.
4. `adm_saved` - the slot admission's saved-conversation lookup (~20603) - now takes the request's picture keys and
   matches a saved picture conversation by tokens AND picture hashes (the main context's restore's own match), so it
   returns only for the same picture; a text request's lookup is unchanged (its keys are empty). The reader pool's
   pre-read stays token-based (that prefetch is text-only; a picture request's file is found by the inline fetch).

**`engines/qfn/include/strata/program/slot_persist.hpp`** (commit `2b2a634c54`): the contract comment listed
"pictures" among the reasons `cached` is false; with a picture slot now cached, that clause is dropped (comment only -
no behaviour).

**`engines/qfn/src/core/turn_save_test.cpp`** (commit `b32b7327ae`): a new block in the existing turn-save suite pins
the fix (below).

## Tests + results (off-card, one module at a time)

Build: `scratch/build-slot-picture-saves` (`-DSAGUARO_BUILD_CONVERSATION_TESTS=ON`, CPU only; `scratch/` is
git-ignored). No GPU touched.

- `turn_save_test`: **131 checks green** - including the 4 new picture checks: a slot's picture conversation is saved
  at its turn with its pictures' keys; after a restart the same picture's follow-up is restored (ids and imgs equal to
  what was saved); another picture with the same placeholder tokens is NOT reused; and a token-only lookup does not
  match it either. The new block also puts the checkpoint's placeholder tokens in step with the live state's, so the
  "another picture" refusal is pinned by the picture key alone (tokens and all matching) - the case the fix turns on.
- `session_dir_test`: **191 green**.
- `slot_persist_test`: **ok**.
- `generate.cpp` syntax-check clean: `g++ -fsyntax-only -std=c++20` with the CUDA 13.1 headers and the build's fetched
  ggml headers, `-DSTRATA_VERSION -DSAGUARO_Q6K_EXPERTS=1 -DSAGUARO_HAVE_DFLASH2=1` - zero diagnostics, exit 0.

## Open questions

- The full engine build (nvcc, the .cu kernels, the link) was not run off-card (no GPU; the house precedent leaves the
  engine build to the card box). `generate.cpp` is syntax-check clean; the manager's card box must compile it.
- The `disk` step's end-to-end pass is a CUDA-host check (below); off-card, `turn_save_test` pins the save/restore
  mechanism. For the manager's run, the two things the step looks for in `server.log` are: (a) the read-back anchor -
  the engine's `sess_event=read` (emitted by the SessionDir disk-read, `session_dir.cpp:1204`, which the slot
  admission's `adm_saved` -> `sdir->fetch` calls), rendered by `serve/qfn_engine.py:870` as "reading ... conversation
  back from disk" - so the fix makes this line appear once the conversation is saved and read back; and (b) the
  per-request reuse line `prompt N tokens = X reused + Y read` (`generate.cpp:28625`) for the same-picture follow-up
  (nearly all reused) and the another-picture follow-up (reuse stops before the picture). The install's own run config
  - which decides the routing - is outside the worktree and was not inspected; the host run confirms (b) and reports
  the exact lines the Bar asks for.

## Manager GPU list

1. **Engine build (CUDA/HIP):** compile `generate.cpp` after the fix (the off-card phase could only syntax-check it).
2. **Vision-smoke `disk` step** (the gate's restart-saves): `tools/qwen4/vision_smoke.py --config "$CFG" --saves`
   against the build (port 8091+, cards per the manager) - report the exact "read back" / "restored N tokens" lines and
   the `prompt N tokens = X reused + Y read` reuse for the same-picture and another-picture follow-ups.
3. **Optionally:** `tools/release_gate.py mangonel saguaro/q1-rel-137`'s restart-saves step, only if the manager asks.

## Notes

Off-card only: no engine run, no card test, no `nvidia-smi`. Stayed inside the worktree; scratch files (the build dir,
the commit-message files) under `scratch/`. Relative paths only; no `cd`, no `git stash`, no `git add -A`.
`serve/qfn_engine.py` was not touched (no re-extraction owed). The PLAN was not committed (it is untracked); this
REPORT is the only file committed beyond the two code commits, force-added past the shared `info/exclude`
(`REPORT-*.md`) the house way.