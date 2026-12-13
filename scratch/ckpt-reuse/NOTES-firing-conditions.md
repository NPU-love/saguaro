# SAGUARO_CKPT_LIVE_REUSE - exactly when the reuse path fires (step-1 analysis)

Read: engines/qfn/src/core/session_log.cpp, session_dir.cpp, conversation_file.cpp,
engines/qfn/src/program/generate.cpp, engines/qfn/include/strata/core/session_log.hpp,
serve/qfn_engine.py.  No engine run, no GPU.

## What the switch does

`SAGUARO_CKPT_LIVE_REUSE=1` (read at engines/qfn/src/core/session_dir.cpp:142 into
`log_format.checkpoint_live_reuse`) turns on `live_reuse` in the session log's append
pass: when a turn save writes a checkpoint-state array (`kCkState`, session_log.cpp:117),
the save compares that array's bytes against the chunks the file's PREVIOUS commit holds
as its live state (`kLiveState`, same image index and part - session_log.cpp:660-681,
lookup at :661, byte compare at :665-675) and, when every chunk matches, adopts the old
offsets instead of writing the state again (:676-679).  Gated at session_log.cpp:691:
`reuse && log.checkpoint_live_reuse && ((a.key >> 40) & 0xFF) == kCkState`.
`reuse` is `have` - the save extends an existing readable file of the same identity
(session_log.cpp:577-588, :724 `place(have, ...)`) - so a compaction (`place(false, ...)`,
:734) never reuses, and a save that births a new file never reuses.
Pinned by engines/qfn/src/core/session_log_test.cpp:302-332 (the newest checkpoint's state
= the file's previous live state -> `reused_bytes >= ck_state` with the switch, `< ck_state`
without; a checkpoint that is not the live state reuses nothing).

## The request sequence that makes it fire

Per conversation, from the SECOND turn save on, with the client returning the history
verbatim (the assistant reply exactly as answered, reasoning included - the engine saves
the reply WITH reasoning, `live.swap(consumed)`; see REPORT-ckpt-usage in history at
2f2ee357cd):

1. Turn N-1 ends; its turn save is captured (generate.cpp:13180-13303, queued via
   `SessionDir::write_turn`) and LANDS - the file's newest commit now holds, as its live
   state, the running state at the end of turn N-1.
2. Request N arrives; the engine reads the prompt in two parts and takes a checkpoint at
   the last `<|im_start|>` past the resume - `turn_at` (generate.cpp:26812-26816: "a
   checkpoint there ... that checkpoint is the one it reuses"; taken at :27364-27365 solo,
   :21057-21058 + :21433-21450 batch admission).  That checkpoint's state IS the state at
   the end of turn N-1 - byte-identical to the file's live state from step 1.
3. Turn N ends; its turn save writes the live state (new bytes, written) plus the picked
   checkpoint.  The pick with the defaults (`--prompt-cache 6`, spread off, tail off,
   `--prompt-cache-every 16384` unreached): `wo.deepest_checkpoint_only = true`
   (session_dir.cpp:675) -> the file's deepest checkpoint alone
   (conversation_file.cpp:1266-1268 via session_log.cpp:152-164) - and the deepest is the
   step-2 message-start checkpoint (decode takes no checkpoints; the periodic one needs
   16384 fresh tokens, `--prompt-cache-tail` and `SAGUARO_CACHE_MESSAGE_BOUNDARY` are off
   by default).  Its state matches the file's live state -> with the switch on, ~118 MiB
   of state (36 GDN layers fp32 + conv history; docs/SETTINGS.md:2382) is reused instead
   of written.

Observable: the turn save line's "MiB already in its file" grows and "MiB written" drops
(session_dir.cpp:696-704, engine stderr as "saguaro serve: session dir: turn save (main|slotN): ...").

## What breaks it (the plan's five candidates, answered)

- **Turn save pending vs a live checkpoint** - THE breaker, and why the 12-12 A/B wrote
  identical bytes.  The serve path hard-codes a 120 s write-behind delay
  (generate.cpp:19502-19504, `so.turn_save_delay = 120 s`; env override
  SAGUARO_TURN_SAVE_DELAY_S at session_dir.cpp:145-148).  When the conversation's next
  request goes on in place before the save is due, `TurnHold::begin` (generate.cpp:13028-13031)
  calls `cancel_turn(track, "went on", only_deltas=true)` - every queued DELTA save goes
  (session_dir.cpp:608-627, the `due > now && delta` test at :615; the first WHOLE capture
  is spared and lands - it births the file).  The file's live state stays one turn behind;
  the new message-start checkpoint (end of N-1) no longer matches it (end of N-2), the
  save re-bases on the file's last landed commit (session_dir.cpp:636-642,
  generate.cpp:13226-13244) and writes the checkpoint state again.  With the 12-12
  replay's 3-120 s pauses (< 120 s delay), every delta save was dropped: nothing ever
  matched, both arms wrote the same.  Reuse needs the previous turn's save to have LANDED
  before the next one is written: gap > delay, or SAGUARO_TURN_SAVE_DELAY_S=0 on both arms.
  (Also breaks: a drop by the day's write budget or SAGUARO_TURN_SAVE_MIN_TOKENS
  (session_dir.cpp:583-601), a skip "the turn save before it did not land"
  (session_dir.cpp:641-642, :664), and the first save of a conversation - no old file.)
- **Eviction** - does not break it by itself.  A RAM-park eviction keeps the file and the
  chain; the return restores (ckpt_use kind=ram) and the next save extends the same file
  (track's path, else `supersedes`/`head_prefix` match, session_dir.cpp:648-660).  The
  first capture at the new place is a WHOLE capture (the track is new) - and it still
  reuses: its picked message-start checkpoint matches the file's live state when the last
  landed save was the previous turn's.  What breaks it: the FILE going away (folder cap
  eviction / deletion) - the next save births a new file, no old live state to compare.
- **Resume after N s** - not a breaker; the resume is what the ckpt_use lines count
  (generate.cpp:12835-12843, kinds ram/disk/slot/borrow/pin/chain; the server's
  sess_event=ckpt_use at :25153 rewind, :25533 disk_live, :25606 disk_ckpt/slot_grid).
  It matters to the workload only because a 2-slot host with 4-8 conversations forces
  evictions, and because the resume's TTFT is the figure the save policy moves.
- **Thinking stripped in the returned history** - breaks it.  The stripped history's ids
  diverge from the engine's at the previous reply's start; the engine cannot continue in
  place (own-rewind / checkpoint-at-or-below-the-divergence path), the new save's live and
  checkpoint states differ from the file's, and the file's old tail becomes garbage
  (compaction later).  The bench returns every assistant reply verbatim.
- **Tool-call gaps** - the gap itself is fine; its LENGTH against the write-behind delay
  decides (above): 20-60 s gaps under the 120 s default delay drop every delta save, so
  reuse never fires on the default policy - the A/B must pin SAGUARO_TURN_SAVE_DELAY_S=0
  (both arms) or make the gaps exceed the delay.
- Deeper-checkpoint caveat: with SAGUARO_CKPT_SPREAD on, the file carries the spread set
  (conversation_file.cpp:1249-1264 - newest two + spacing + pins + root); the newest
  message-start checkpoint is still in the set, so reuse fires for its arrays while the
  others write.  With spread off and a turn whose fresh tokens reach
  `--prompt-cache-every` (default 16384) or `--prompt-cache-tail`, the DEEPEST checkpoint
  is no longer the message-start one and the single-checkpoint pick does not match - no
  reuse for that save.

## Why the 12-12 A/B read ckpt_use=0

`ckpt_use` counts checkpoint USES (takes-over: generate.cpp:12835), not save-side reuse.
12 conversations that stay in the RAM cache / slots never take over -> ckpt_use 0 whatever
the switch does; the save-side figure is the turn save line's "already in its file" MiB
and the tree's /proc write_bytes floor.  The new bench forces takes-over (4-8 conversations
on a 2-slot host) AND reads the save-side figures.

## Log lines the bench parses (formats from the source; the production log at
/opt/llm/saguaro/saguaro-qwen4-35b-a3b-ud-q4_k_xl.log is outside the worktree - not read)

- engine stderr: `saguaro serve: ckpt_use kind=<ram|disk|slot|borrow|pin|chain> sub=<live|first|deep|->
  tokens=<n> end=<n> gap=<n> age_s=<f> src=<ram|disk|-> serial=<n> rewind=<0|1>` (generate.cpp:12837)
- engine stderr: `saguaro serve: session dir: turn save (<label>): <n> tokens, <w> MiB written,
  <r> MiB already in its file, <h> MiB hashed, <c> MiB compared with its file, <ms> ms in the
  background; the capture took the serve thread <ms> ms[ (whole capture)]` (session_dir.cpp:697,
  prefix generate.cpp:19495)
- engine stderr: `saguaro serve: session dir: turn save (<label>) dropped: ...` / `... skipped: ...` /
  `... failed: ...` (session_dir.cpp:585, :594, :472, :664, :713)
- engine stderr: `saguaro serve: session dir: appended <n> tokens: <w> MiB written, <r> MiB already in
  its file (<t> MiB) in <s> s (<d> older file(s) of it dropped)` (session_dir.cpp:751)
- serve stdout: `INFO sess_event=<what> sess_tokens=<n> sess_bytes=<n> sess_ms=<f> sess_why=<why>`
  (session_dir.cpp:1278; what in turn_saved/turn_dropped/turn_skipped/ckpt_use/restored/parked/...)
- serve stdout: `INFO sess_event=ckpt_use sess_tokens=<n> sess_bytes=0 sess_ms=0 sess_why=<rewind|disk_live|disk_ckpt|slot_grid>`
  (generate.cpp:25153, :25533, :25606)
- engine stdout: `RDONE rid=<n> new=<n> ms=<f> stage_ms=<f>` (generate.cpp:27385, :28228) - the
  request's own re-read tokens (prompt minus reused)
- engine stdout: `BRA <slot> 1 prompt=<n> reused=<n> read_ms=<f> wait_ms=<f>[ stage_ms=<f>]`
  (generate.cpp:18497, :21664, :22520) - the batch path's same figures
- engine stdout: `PP <pos> <total> <ms> <tok/s> new_read=<n> read_ms=<f> rid=<n> stage_ms=<f>`
  (generate.cpp:14160, :25918, :25998, :27315)