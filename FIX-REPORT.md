# FIX-REPORT.md - p5-conv-identity review fixes

The fixes for `REVIEW-RESULT.md` (verdict **FIX-FIRST**) against `PLAN-p5-conv-identity.md`.
The review found one blocking correctness regression (**F1**: a consumer that leaves before its
BPLACE is read leaves the placed slot's queue stale - a silent output-corruption path the base did
not have), two lower behaviour regressions (**F2**, **F3**), three nits (**F4**, **F5**, **F6**)
and three Info items.  **Every finding is addressed**: F1-F6 are fixed (each in its own commit),
the three Info items need no change (verified below, with the reasons).  CPU only throughout: no
GPU code built or run, no engine, no `nvidia-smi` - the cards served other work, by rule.  The GPU
work owed to the manager is listed at the end (the review's own list, unchanged: these fixes are
driver-side only - the engine's intake side is untouched).

Base: `3b3f7a5ef8` (the review's `REVIEW-RESULT.md` commit).  Diff `3b3f7a5ef8..HEAD` (this report
excluded): 6 files, +238 / -55.

| commit | finding | what |
|---|---|---|
| `f4d2f3038d` | **F1** (the FIX-FIRST) | the BPLACE booking shared by `_control` and `_drain_control` + the two tests |
| `de5772f20d` | **F2** | the turn record's mode/tier ride the per-request live record, not the shared `_bplace` |
| `cba00a5791` | **F3** | an anonymous admission stamps the slot's conversation None over what it held, as the base did |
| `ae905fc75e` | **F4** | the send path's slot takes the range guard the booking side already has |
| `54e3af9ddd` | **F5** | test_lone_in_main's fake places by `decide()`'s LRU answer, not its first-free policy |
| `0b62a8ef71` | **F6** | the report's vestigial list gains `_park_slot` / `SLOT_PARK_S` |
| (this report) | - | committed past the shared exclude, the house way |

---

## F1 (medium, the blocker) - fixed

**The finding.**  The new flow sends BGEN slot-less and learns the row only from BPLACE, which
`_control`'s BPLACE branch reads and books.  A consumer that left while `_control` was suspended on
a heartbeat yield before BPLACE arrived (phase "admit", the row unknown; the realistic window is
slot admission off, where a BGEN waits behind the in-flight old-way request) had its BPLACE later
consumed **unprocessed** by the finally's `_drain_control` (no BPLACE branch there): `live["slot"]`
stayed None, the early-exit recovery was a no-op, `slot` stayed None, and the finally's
`if slot is not None:` block - the only thing that would drain the queue - was skipped.  The orphan
ran to completion on the placed slot, its BRP/BRA/BT/BDONE lines piled up in `slot_q[sl]` unread,
and the next request the engine placed there answered with the orphan's tokens - a silent
corruption cascade.  The base never allowed it (it knew the slot before the send: the pre-send
drain plus `_release_slot_when_done` riding the known slot collected the orphan's lines to its
BDONE in every early-exit case).

**What changed** (the review's fix direction, taken):

- `serve/qfn_engine.py:2133` - the BPLACE branch's body is extracted into
  `_book_bplace_line(line)` (the booking verbatim: parse, `_bplace`, the claim under `slot_cv`,
  `live["slot"]` / `slot_live`, `slot_conv`, `slot_kept` / `slot_held`, `logctx.set_slot`).
  `_control`'s BPLACE branch (qfn_engine.py:2115-2119) calls it, as does `_drain_control`
  (qfn_engine.py:2203-2209, new branch).  A BPLACE the drain consumes now still stamps
  `  live["slot"]` and claims the row, the existing recovery (qfn_engine.py:2834-2836) sets `slot`,
  the BADM-1 path sets phase "slot", and `_release_slot_when_done`'s wait collects the orphan's
  lines to its BDONE (BSTOP is a no-op on a finished request; a read still running stops at its
  BRA 0 / BDONE and the wait collects either way).
- The shared `_bplace` write the drain performs cannot race a concurrent request's send-side
  reset: the finally's drain runs while the request still holds the ctl lock (it releases it only
  after, qfn_engine.py:2847-2848), and every send resets `_bplace` under that same lock.

**Tests** (the review's suggested shape, both verified to fail on the pre-fix source):

- `serve/test_qfn_slot_alloc.py` `TheDrainBooksWhatControlReads` - the drain books what `_control`
  would book (`_bplace`, `live["slot"]`, the claim, `slot_live`, `slot_conv`, `slot_held`), and a
  malformed BPLACE rides the drain unbooked.
- `serve/test_slot_solo.py` `LateBplace` - end to end: a fake that answers the first BGEN's BPLACE
  only after 1.0 s (the driver's heartbeat shortened to 0.2 s - `EngineClient.HEARTBEAT_S`,
  restored in cleanup - so the consumer leaves on its first heartbeat, mid-admission), then the
  second request on the same slot asserting **its own tokens** `[11, 12, 13]` - never the orphan's
  `[901, 902, 903]` - and an empty slot queue.  On the pre-fix source it fails exactly where the
  review describes (the orphan's lines left unread in the slot's queue); 3/3 stable on the fix.

## F2 (low, race, metrics-only) - fixed

**The finding.**  `QfnEngine._admission_wait`'s override fed the turn record's mode/tier from
`getattr(self, "_bplace", None)` - and it runs after `generate_batched` released the ctl lock (the
queued phase releases it before `_admission_wait`), outside the admission-window serialisation the
`_bplace` / `_adm_live` / `_adm_conv` trio relies on.  A concurrent request can reset `_bplace` and
answer its own BPLACE before this request's `on_turn` reads it: a mislabelled metrics record.

**What changed**:

- `serve/qfn_engine.py:2163-2167` - `_book_bplace_line` stamps `live["mode"]` / `live["tier"]` onto
  the per-request live record beside `live["slot"]` (the review's fix, verbatim).
- `serve/server.py:12615-12621` - the override reads them from there: `fact(slot=slot,
  mode=live.get("mode"), tier=live.get("tier"))`.
- The send-side reads of `_bplace` (the `ask()` closure, the `None` check, the slot assignment)
  stay: they run under the ctl lock, before its release, where no concurrent send can reset it.

**Tests**: `serve/test_qfn_slot_alloc.py` pins the stamping on both booking paths (the `_control`
branch's and the drain's); `serve.test_turn_metrics` 14 OK - the record still carries BPLACE's
mode/tier (`test_solo_turn` asserts `("new", "none")` through the real Service).  No test of the
race itself: the window is nanoseconds and the consequence was metrics-only; the fix removes the
shared read outright, which the existing record assertions pin.

## F3 (low, behaviour change vs the base) - fixed

**The finding.**  The BPLACE branch stamped `slot_conv` only when the request carried a
conversation id; the base stamped unconditionally (base qfn_engine.py:2537).  An anonymous request
admitted on a slot that previously held conversation X left X stamped, and when the anonymous
request's BDONE stamped `slot_held` with its own tokens, `holds_conversation(X)` returned True -
the Monitor's Context panel claimed X was still held when the slot no longer held it.

**What changed**: `serve/qfn_engine.py:2168-2174` - `_book_bplace_line` stamps
`self.slot_conv[sl] = conv` unconditionally (conv None for an anonymous request), as the base did.

**Tests**: `test_a_bplace_without_a_conv_names_only_the_row_mode_and_tier` pinned the miss (it
asserted `slot_conv[1] is None` on a fresh driver where the slot was never stamped) - the review
said so; it now stamps a previous conversation on the slot first, so the test pins the overwrite.

## F4 (nit, robustness) - fixed

**The finding.**  `slot = self._bplace["slot"]` took the engine's row as given: the booking side
guards with `0 <= sl < len(self.slot_busy)`, the use side did not - an out-of-range slot would
IndexError the request thread instead of a clean EngineDied.

**What changed**: `serve/qfn_engine.py:2670-2678` - the use side takes the same range guard: an
out-of-range row ends the request with EngineDied (the finally's drain still reads the admission's
control lines to its BADM, leaving the channel clean; nothing was booked, so nothing is given
back).  Defence in depth - the engine cannot emit such a line (it places only its own rows, and
conv_place's disambiguation keeps the old form's slot honoured).

**Why no test**: the review scopes this as defence-in-depth; the booking side's guard is pinned by
`test_a_row_outside_the_batch_books_nothing`, and the use-side guard would need a fake engine
emitting an impossible line.  Disclosed, not tested.

## F5 (nit, test fidelity) - fixed

**The finding.**  `test_lone_in_main`'s rewritten assertion pinned the fake's first-free policy,
not `decide()`'s answer: the real `decide()` answers slot 1 in that scenario (the prompt matches no
held start - `held_prefix` 0, `edited_prefix` below the bar - so the LRU step takes the slot
released earlier, b's), the same slot the base's `pick_slot` picked, which is why the old
expectation said 1.

**What changed** (the review's first option - the fake mirrors `decide()`'s rules, as test_slot_solo's
does for the held-prefix case): `serve/test_lone_in_main.py`'s fake gains the LRU's order -
`last_used` per slot, 0 until first use, stamped when a request ends (the engine's `slot_used`,
which generate.cpp's conv_place reads for decide()); placement takes the free slot with the oldest
last use, ties the first in natural order (decide()'s walk replaces only on a strictly smaller
`used`, as `min()` does).  The held streams stay unmodelled: the tests' prompts hold nothing the
fake's slots serve, so decide() looks at no held stream in these scenarios and the LRU step decides
- the same answer the real engine gives (the review verified this rule-by-rule).  The expectation
returns to the base's pin: `["BGEN 0 1", "BGEN 1 2", "BGEN 1 1"]`.  The module's other pins are
unchanged under the LRU fake (a fresh engine's ties take the first free row, as before; the
cancelled request's successor takes the never-used row, which the real engine's empty-before-held
step agrees on).

## F6 (nit, disclosure) - fixed

**The finding.**  `_park_slot` / `SLOT_PARK_S` are caller-less since the switch (the ERR BGEN path
no longer parks - the engine places; there is no slot to park) and were not in the report's
vestigial list.  Verified: the only occurrences are their own definition and its internals.

**What changed**: `REPORT-p5-conv-identity.md` deviation 3 - one sentence adding
`_park_slot` / `SLOT_PARK_S` to the disclosed list (the review asked for the disclosure, not a
removal: pre-existing code, dead since this plan's switch, no behaviour - the same category as the
items already listed).

## Info items - no change, with the reasons

- **The report's commit-table typo (`feff647d0` vs `ffeff647d0`)**: verified - the report already
  carries the correct 10-char `ffeff647d0` in both places (the table and the step-1 section); the
  9-char string is a substring of it.  No typo exists in the file; nothing to fix.
- **Plan item 4's reused-count comparison vs the `.txt` fixture replay**: no change - the review
  verified the premise itself (the fixture records each admission's reused count without its
  prompt, so neither the old nor the new match can be recomputed from it, and the old driver-side
  matcher is deleted by this plan): REPORT deviation 2 stands, and the review flags the literal
  replay (which would need a new recording with prompts) for the manager to judge.  The item is met
  in substance (conv_identity_test's old-vs-new `reused` comparison over the plan's fixtures).
- **The generated-file rule** (serve/qfn_engine.py changed only via source + generator): the
  mandated route does not exist in this worktree - `engines/qfn/serve/server.py` and
  `tools/saguaro/extract_qfn_engine.py` are not in the tree (verified), and serve/qfn_engine.py
  declares itself the source (line 3: "This file is the source: edit it directly"); the review's
  own Info confirms it has always been edited directly.  The generated artefacts of this change are
  the wire codecs (serve/wire/wire_gen.py, runtime/wire/wire_gen.{hpp,cpp}, docs/WIRE.md from
  wire/schema.toml via tools/wire/gen.py) - **untouched by these fixes** (no wire change; the review
  verified them in sync: `gen.py --check` green, 47 messages).  Disclosed.

## Tests run (CPU only, one module at a time)

- engines/qfn conv_identity_test, host `g++ -std=c++17 -Wall -Wextra -Werror`: **64 checks passed**
  (the plan's engine unit test; no engine code changed by these fixes - re-run to confirm).
- `serve.test_qfn_slot_alloc`: **8 OK** (6 existing + the 2 new drain tests).
- `serve.test_slot_solo`: **4 OK** (3 existing + LateBplace; 3/3 stable).
- `serve.test_turn_metrics`: **14 OK** (the F2 path through the real Service).
- `serve.test_lone_in_main`: **8 OK** (the F5 fake; 3/3 stable).

Both new F1 tests were checked against the pre-fix source first (the booking removed from the
drain): they fail exactly where the review describes and pass on the fix.  No GPU code was built or
run as a GPU binary, no engine, no `nvidia-smi`; temp files under `scratch/` (gitignored).

## GPU work owed to the manager (not run here, by rule - the review's list, unchanged)

These fixes are driver-side only (serve/qfn_engine.py, serve/server.py, the serve tests, the
report); the engine's intake side - conv_place, the BPLACE answer, the engine-log placement line -
is untouched, so the review's list stands as it is:

1. The engine's **CUDA + HIP build** of generate.cpp (conv_place, the BPLACE answer, the
   engine-log placement line), conv_identity.hpp and the regenerated runtime/wire C++: built here
   was the host compiler over the pure-decision test only (conv_identity_test).  The card build is
   owed.
2. The **on-card run of a real BGEN intake** - the engine placing requests, answering BPLACE,
   writing "saguaro conv:" - the fakes model the intake and conv_identity_test pins the decision;
   nothing card-side was exercised.  (F1's fix changes driver-side code only; the intake side is
   unaffected.)
3. The **frame mode's live wire-3 end-to-end** - bplace / conv / gt are in the schema and the
   engine's intake writes BPLACE, but no engine speaks wire 3 yet (future work, as step 2 recorded
   it).

## Rules kept

- Worktree containment: relative paths only; no path outside the worktree read, listed or written
  (the one exception the run allows: the venv's interpreter for Python); temp files and command
  output under `scratch/`.
- No GPU: no CUDA/HIP test binary, no engine, no `nvidia-smi`; the C++ test above is the host
  compiler over pure-decision code.
- Named-path commits (`git add <file>`), never `git add -A`; one commit per finding; no `git
  stash`; no `pkill -f` / `pgrep -f`; no sub-agents; no questions asked (unattended); no `cd` /
  `cd ..`; no Co-Authored-By / Claude-Session / Assisted-by lines.