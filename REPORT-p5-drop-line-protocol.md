# REPORT-p5-drop-line-protocol.md - P5 item 10: the line protocol's pause half rides wire 3

PLAN-p5-drop-line-protocol.md (ref/PLAN-migration.md P5 item 10: "Delete P3's interim line protocol
once wire 3 carries `paused`/`resumed`").  Base: p5-engine-client (HEAD ad4f517cab + this branch's
two commits).  CPU only throughout: no GPU, no engine build, no nvidia-smi; no path outside the
worktree; relative paths only; scratch/ for temp output; named-path commits, no `git add -A`.

## The plan's premise vs this tree's state (read this first)

The plan says to read "the interim protocol in the tree (p3-line-protocol's branch
saguaro/q1-p3-line-protocol; grep the engine and server for its message names)".  Grepping the tree
for its message names (BPAUSE / BRESUME / BWAIT, ARCH 1.2) finds **no code**: the branch was never
merged into this base (`git merge-base --is-ancestor` of its int-p3a merge 62b27b2f55 and of the
branch itself against HEAD: both fail; no BPAUSE/BRESUME/BWAIT/PAUSE_LINES/_pause_line/pause_view/
last_pause in serve/, engines/qfn/, tools/, runtime/, tests/; no serve/test_line_pause.py).  The
engine prints no pause lines either (that half was p3-pause-engine's, also absent).  So the
line protocol's *pause half* - the thing item 10 deletes - does not exist in this tree, and the
wire's carriers for it did not exist until this branch.  What the item could and did deliver here:

1. **Wire 3 carries paused / resumed** (and the third line the interim protocol carried, bwait) -
   the precondition item 10 names - as wire-3 frames in wire/schema.toml + the regenerated codecs.
2. **EngineClient switched to them**: the frame mode dispatches the three frames by name (the
   stand-in language - "today's stand-in is `bidle`" - gone), pinned by a new test over the fake.
   The QFN engine side has nothing to switch in this tree: no engine speaks wire 3 yet (the
   engine-side carriers are the later engine work, GPU-side - owed to the manager, below), and no
   engine prints the lines to stop printing.
3. **The deletion itself: nothing to delete here.**  The line protocol's pause-half encoder, parser
   (QE's `_pause_line` / SLOT_LINES entries / pause_view), tests (serve/test_line_pause.py) and docs
   exist only on the unmerged saguaro/q1-p3-line-protocol branch.  The whole text line protocol
   (QE's parser, the engines' protocol_printf writers) stays in charge: deleting it now would break
   every live engine (none speaks wire 3), and the migration plan conditions the drop on wire 3
   carrying the messages end to end.  The LegacyDriver path is untouched (nothing of it is in this
   tree, and no file outside this branch's three was edited).

The tree's own precedent records the same state: REPORT-p5-engine-client.md's open question 3 -
"ARCH's target events paused{cause, bytes} / resumed{ms} ... are not in wire/schema.toml yet ...
EngineClient's frame mode dispatches by name ..., so those events ride the stream when the schema
gains them - no client change will be needed" - and REVIEW-RESULT.md's O4 ("paused/resumed's schema
home is a later item's").  This branch is that later item.

## What changed

### Step 1 - the schema and the generated codecs (commit 17c80fd87f)

- `wire/schema.toml`: three new engine->server messages, kinds 71-73 (the event band continues;
  no kind reused):
  - `paused` (71): slot i32, cause str, bytes i64 - ARCH 1.2's `BPAUSE <slot> <cause> <bytes>` /
    ARCH's event paused{cause, bytes}.  cause: memory | game | vision | card_in_use | deadlock_break.
  - `resumed` (72): slot i32, paused_ms i64 - `BRESUME <slot> <paused_ms>` / resumed{ms}.
  - `bwait` (73): slot i32, reason str - `BWAIT <slot> <reason>` / queued{pos, reason}, slot-shaped.
  The line protocol's slot shape is kept deliberately: the slot's record stays reserved through a
  pause and is freed only by the slot's bdone (P3-BREAKDOWN Q8, which ARCH 1.2 pins), and the
  server treats all three as heartbeats with their reason (SCHED-11).  The header comment names
  them as the P5 item 10 addition and records where the pause half stood (ARCH 1.2, the unmerged
  p3-line-protocol branch).
- Regenerated (never hand-edited; `tools/wire/gen.py --check` green, 49 messages,
  sha256:455bf8ff8dfc0c21b9164d16df7ce7c061e1ac50368480848e5f8cac1b43a13b):
  `runtime/wire/wire_gen.hpp`, `runtime/wire/wire_gen.cpp` (struct Paused/Resumed/Bwait with
  encode_/decode_ both), `serve/wire/wire_gen.py`, `docs/WIRE.md`.

### Step 2 - EngineClient switched (commit 996cf0c4ce)

- `serve/engine_client.py`: the module docstring and `read_frames`' category list now name
  `paused` / `resumed` / `bwait` (kinds 71-73) as the lifecycle's carriers instead of bidle the
  stand-in; the dispatch itself is unchanged by design - the three frames ride the by-name dispatch
  like every other event (the `on_message` hook's, else the control queue's), which is exactly what
  the p5-engine-client report said the client would need no change for.
- `serve/fake_wire_engine.py`: `FE_PAUSE=1` - a paused, a bwait and a resumed for slot 0 after the
  handshake; the FE_BIDLE comment no longer calls bidle the lifecycle's stand-in (bidle stays its
  own event, kind 62).
- `serve/test_engine_client.py`: `test_the_pause_lifecycle_frames_ride_the_stream` - the three
  frames' names and fields over the real pipe pair, both through the `on_message` hook and onto the
  control queue without one; the module docstring lists the lifecycle category; the bidle test's
  comment updated to match.

### Step 3 - the deletion: no-op in this tree (no commit; nothing to delete)

Verified absent (greps recorded above): no BPAUSE/BRESUME/BWAIT parser or writer in serve/ or
engines/qfn/, no serve/test_line_pause.py, no line-protocol pause docs in docs/ (docs/WIRE.md is
generated; ref/ is untracked reference material and untouched).  The remaining "pause" hits are
other engines' own PAUSE commands (tests/ds4_serve_wire_test.cpp, tests/mm3_serve_wire_test.cpp -
the maya/LegacyDriver family, untouched by rule) and the card checks' log-evidence pause line
(tools/card_tests/test_card_checks.py - the engine's stderr read-cut evidence, not the line
protocol).  The full text line protocol stays: it is the live protocol (P5's exit lists "QE's line
parser" among the deleted only once the engines carry wire 3 - later engine work).

## Tests run and their results (CPU only, one at a time, TMPDIR=scratch)

| Test | Result |
|---|---|
| `python3 tools/wire/gen.py` + `--check` | rc 0, "wire codecs are up to date with wire/schema.toml (49 messages, sha256:455bf8ff...)" |
| `python3 -m unittest serve.test_wire_codec` (the plan's "wire codec round-trip for the new frames") | 11 OK - test_every_message_round_trips covers all 49 messages, the three new ones included |
| `python3 -m unittest tools.test_wire_cpp_codec` (the C++ codec's round trip - regenerated in step 1) | 1 OK (host compiler -std=c++17 -Wall -Wextra -Werror) |
| `python3 -m unittest serve.test_engine_client` (the plan's "the engine-client tests") | 32 OK, among them the new test_the_pause_lifecycle_frames_ride_the_stream |
| "the serve tests that covered paused/resumed" | none exist in this tree (serve/test_line_pause.py is the unmerged p3-line-protocol branch's); the lifecycle coverage here is serve.test_engine_client's two lifecycle tests, run above |

No test weakened; no existing test file's assertions changed (test_engine_client's only edits are
the new test, the docstring bullet, and the bidle test's comment).

## GPU work owed to the manager (listed, not run)

- The QFN engine's wire-3 output: when the engine side carries wire 3 (the later engine item), its
  pause paths must emit the `paused` / `resumed` / `bwait` frames through the wire writer (the
  ARCH 1.2 causes: memory, game, vision, card_in_use, deadlock_break), and the engine's CUDA+HIP
  builds verify it.  Nothing in this branch touches engine code; the schema + codecs are ready.
- The frame mode's live end-to-end against a real engine (no engine speaks wire 3 yet - unchanged
  from the p5-engine-client report's open question 4).

## Open questions

1. **The p3-line-protocol branch's fate.**  Its driver half (QE's `_pause_line`, pause_view, the
   SCHED-11 timeouts, /metrics/prometheus's saguaro_pause_seconds_total{cause} /
   saguaro_paused_bytes{cause}, serve/test_line_pause.py) was never merged into this lineage.  When
   it is merged (or its equivalent re-lands), its parser should land as a *frame-mode* consumer of
   kinds 71-73, not as new text lines - this branch's schema + dispatch are the home for it.  If it
   is dropped instead, the frames stay schema-only until the engine side carries them (harmless:
   unused kinds decode to nothing today's engines emit).
2. **The field names.**  `resumed.paused_ms` follows the line protocol's BRESUME <paused_ms> and
   the p3 branch's metric, not ARCH's `resumed{ms}`; `bwait` follows ARCH 1.2's BWAIT rather than
   the ARCH target event's `queued{pos, reason}` (no position exists in today's engine).  Kinds are
   stable and never reused, so a rename now is cheap and a rename later is not - if the manager
   prefers the ARCH spellings, now is the moment.
3. **The `line` notes.**  The three messages' `line` notes say "no engine prints it today" - they
   document ARCH 1.2's intended text form, not a writer in this tree.  Deliberate: the schema is
   "the one source of every engine<->server message", and the pause half's text form existed only
   on paper (the unmerged branch) and in ARCH.

## Deviations disclosed

- **The report's tracking status.**  The plan says "REPORT-p5-drop-line-protocol.md untracked"; the
  run instruction says "write ./REPORT-p5-drop-line-protocol.md ... and commit it".  Committed,
  force-added past the shared info/exclude that names REPORT-*.md - the house way (precedent:
  REPORT-p5-engine-client.md, REPORT-int-p5a.md, REPORT-int-p5a/int-14b's same disclosed deviation).
  The deviation is the tracking status only.
- **Step 3 is a no-op.**  The plan's deletion presumes the p3-line-protocol's pause half is in the
  tree; it is not (verified above).  Nothing was deleted, and no commit exists for step 3.
- **The engine-side switch is not done here.**  Plan step 2 says "switch the QFN engine ... to
  them"; no engine speaks wire 3 in this tree, and the engine's carriers are GPU-side engine work
  (owed to the manager, above).  The serve-side switch (EngineClient) is done and tested.
- **serve/qfn_engine.py was not edited** (the run instruction's generator route - engines/qfn/serve/
  + tools/saguaro/extract_qfn_engine.py - does not exist in this tree; the file declares itself the
  source at its line 3; the route's inapplicability is the established house state, verified by
  every P5 wave-A review).  No engine-side or QE change was needed for this item regardless.

## Rules checked

- No GPU: no CUDA/HIP test binaries, no engine, no nvidia-smi; every test above CPU-only (fakes,
  host compiler only).  GPU code: none built.
- Worktree containment: relative paths only; nothing outside the worktree read, listed or written;
  temp output under scratch/ (untracked, gitignored).
- Named-path commits (git add of the changed files), never git add -A; no git stash; no pkill -f /
  pgrep -f; no cd / cd ..; no sub-agents; no questions asked (unattended).
- Only the plan's test modules run, one at a time (the wire codec round trips, the engine-client
  module); no test weakened.
- Generated files carry no hand-edited side (gen.py --check green).
- No Co-Authored-By / Claude-Session / Assisted-by lines.