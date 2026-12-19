# REPORT-turn-save-commit-miss - the turn save "failed: the file is not at the commit this turn continues", found, fixed, pinned

Base ba4dc3f9b (1.4.0-beta.9, the plan's rel-140b9), branch `saguaro/q1-turn-save-commit-miss`.
Commits: d74cb8d45 (the folder fix + the reproducing test), 8cb1be528 (the serve-loop half), this report.
CPU only: no GPU binary, no engine, no nvidia-smi; everything under scratch/; the worktree only.

## The cause - a missed commit update, not a race

The check that logs the line is session_log.cpp:583 (save_core): a delta turn save - one that names chunks it
does not hold (the K/V keep mask's `from` offsets) - lands only on the file whose current commit is the
track's `base`, else it is refused and nothing changes.  The refusal is correct; what was wrong is that the
folder let a track's commit fall behind the file it names.

A conversation's appending file (.sessionlog) moves on in exactly two ways, both inside SessionDir's single
writer thread: a turn save's own landing (which updates the track: commit, saved_tokens, written_seq) and a
WHOLE write - a parked image the caller handed to `write()` - which extends the file in place (session_log_save)
and updates NO track.  The serve loop has one place where that whole write happens while the place's track is
still alive: park_body's elastic-idle handoff (generate.cpp, the RAM-floor path - "the capture is done and the
host is under its floor", reached with SAGUARO_ELASTIC_IDLE and the MEM-9 host-RAM give-way).  It hands the
captured image to `sdir->write(...)` and returns - but unlike the stored park a few lines below (which does
`sdir->write(conversations.newest())` + `th.reset_parked()`), it never resets the place's TurnHold.  The
image's write extends the conversation's file; the track keeps the commit from before it.

The event sequence (the soak's one "failed" line per run):

1. A conversation sits in a batch slot; its turn save has landed: file F holds commit C1, the place's
   SessionTurnTrack names F at C1 (saved_tokens, written_seq with it).
2. The conversation goes on / the slot goes idle.  Its turn save is either landed or never queued (the
   handoff's persist_slot lands any queued save first - land_turn - so the handoff runs with none queued).
3. Memory pressure persists the slot (elastic idle, or MEM-9): park_body captures the whole conversation;
   the host is under its RAM floor after the capture, so the image goes to the folder's BACKGROUND writer
   and the path returns - the track survives, naming F at C1.
4. The writer writes the image: it supersedes F and EXTENDS F (C1 -> C2).  The track still names C1.
5. The conversation's next delta turn save (the place's next stay restores through TurnHold::begin, which
   keeps the track; or, on the MEM-9 path that does not release the slot, the same slot's next turn) reaches
   save_core with base=C1 while F stands at C2: "the file is not at the commit this turn continues".  The
   folder logs "turn save (X) failed: ...; the next one is written whole", breaks the track, and the next
   capture goes whole - the designed fallback, one "failed" line per occurrence.

Why beta.8 and not beta.7 is not provable from this worktree, but the plausible link is memory dynamics:
beta.8 restored the Metal arena's pressure_tick give-back (e6b4e458c) and landed the paul-oom host-RAM changes
(25f808d09 et al.), which move how often the RAM-floor handoff (step 3) runs.  The bug is latent and predates
both - it fires whenever step 3 runs with a live track.

The plan's other hypotheses, checked:

- MU-3 pressure_tick / the restored give-back: moves arena memory only; it never touches a session file.
  Not a direct path (its beta.8 restoration matters only through the pressure dynamics above).
- A whole rewrite racing an append: no - the folder serializes every write to a file (one writer thread, the
  entry's State::writing); the file's commit moves only through writes the folder itself makes.  Not a race.
- The turn-save delay (a later turn's save landing first): no - one track's jobs are FIFO (write_turn appends,
  turn_write pops the front, land_turn reorders keeping order) and begin() drops not-yet-due delta saves.
- Two slots on one conversation: no explicit guard found against it, but the folder-side fix covers the case
  (every track naming a moved file moves with it, whoever wrote it).
- The conversation cache: the eviction/park path resets the hold correctly; the hole was only the handoff.

## What changed

1. engines/qfn/src/core/session_dir.cpp (+ include/strata/core/session_dir.hpp): `note_tracks_moved_locked`
   (:733) - after ANY successful write to an appending file, every track naming that file takes the file's new
   commit and the tokens it now holds.  Called by the writer's whole-write path (:568, `use_log` only) and by
   the turn save's own success path (:702, which also covers a second place's track naming the same file).  The
   folder now keeps its tracks honest whatever the caller does - the missed commit update is fixed at the
   source, and the class is closed for any future whole-write caller.  Under mu_, as the writer's own bookkeeping
   is (the track's path is written by the same thread under the same lock).
2. engines/qfn/src/program/generate.cpp:14080: park_body's elastic-idle handoff now does `hold.reset_parked()`
   before returning - the conversation leaves the place with its image on its way to the writer, exactly the
   stored park's semantics ("its park's image is written behind"), and the place's track must not outlive it.
   (With fix 1 the track would stay honest either way; this is the place-bookkeeping half and the trigger site.)
3. engines/qfn/src/core/turn_save_test.cpp: the "handoff" block - the fake event sequence, no engine: turn 1's
   save lands; the conversation goes on and its whole image is handed to `write()` (the handoff); flush; the
   continuing turn's delta save must land on the extended file.  Pre-fix it fails as designed ("FAIL: handoff:
   the track took the file's new commit" - the track's commit stays at C1, the delta would be refused); post-fix
   all 8 checks pass, including "no turn save failed" (the miss line never logged).

NOT changed, deliberately:

- session_log.cpp:583's check: correct as designed (a delta names chunks it does not hold; only the file at the
  commit it continues has them; the refusal changes nothing and the next capture goes whole).  After the fix the
  line can only come from a genuine mismatch (a file replaced under a track, corruption) - a real refusal.
- The log wording: the plan asked to replace "failed" with the why only if the miss were an intended fallback
  (a whole write after a give-back by design).  It is a bug, and it is fixed; the line stays for real refusals.

## Files

- engines/qfn/include/strata/core/session_dir.hpp (+5): the method declaration.
- engines/qfn/src/core/session_dir.cpp (+12): note_tracks_moved_locked + the two call sites.
- engines/qfn/src/core/turn_save_test.cpp (+44): the handoff block.
- engines/qfn/src/program/generate.cpp (+6): the handoff's reset_parked.

## Tests run (CPU only, one module at a time, CUDA_VISIBLE_DEVICES= TMPDIR=scratch/tmp)

Build: `cmake -S engines/qfn -B scratch/build -G Ninja -DCMAKE_BUILD_TYPE=Release
-DSAGUARO_BUILD_TESTS=OFF -DSAGUARO_BUILD_CONVERSATION_TESTS=ON` (CPU-only cache; no CUDA/HIP).

| module | result |
| --- | --- |
| turn_save_test | 158 checks passed (150 before + the 8 new); the new block FAILS pre-fix ("handoff: the track took the file's new commit"), the reproduction verified |
| session_dir_test | 201 checks passed |
| stop_save_backlog_test | 626 checks passed (the 620-conversation backlog replay: unchanged) |
| park_release_test | 25 checks passed |
| generate.cpp -fsyntax-only | rc 0, zero output (the house stub gate: -I src/gpu/fake/compat -I src/gpu/fake -I src -I include -I engines/qfn/include -I engines/qfn/metal/include -I runtime/*/include, -DSTRATA_VERSION) |

## GPU / card work owed to the manager (none run here)

- The Mac recheck owed (the plan's note): rebuild the Metal engine on the Mac at beta.9+these commits and re-run
  the 20-min soak (4 convs/2 slots) - the gate line to watch is "turn save (X) failed: ... the file is not at the
  commit this turn continues"; it should be 0 (beta.8: 1 per run, beta.7: 0).  The soak's pressure conditions
  (the arena at 9.9-11.4 GB, the give-back lines) are the ones that fired the handoff path.
- The engine rebuilds for the generate.cpp edit (CUDA/HIP/Metal compile gates) - the edit is host-side inside
  park_body's lambda and passed the host syntax gate; the engine's own compile gates were not run on this box.
- No GPU test binary exists for this change: the session folder and the turn save are pure host code; the
  modules above are the whole CPU surface.

## Open questions

1. The MEM-9 host-RAM give-way path (generate.cpp:25124) calls persist_slot(eidle=true) but does not release
   the slot afterwards (no sl.cached=false in that loop, unlike eidle_tick's): the conversation can stay in
   its slot while its image goes to the writer.  With both fixes the miss cannot occur on that path either
   (the track is reset; the folder would keep it honest anyway), but whether MEM-9 should release the slot -
   or relies on a later VRAM-pressure path to - is worth a look; out of scope here.
2. The beta.7/beta.8 correlation (0 vs 1 per run) is plausible (the pressure dynamics the handoff runs on
   changed in beta.8) but not provable from this worktree; the bug itself is latent and older.
3. The gate note does not carry the full soak log, so the handoff path's firing in that run is inferred, not
   read: the reproduced sequence is the only path found that moves a conversation's file without the track
   naming it moving too - and the folder fix closes the class regardless of which caller did it.