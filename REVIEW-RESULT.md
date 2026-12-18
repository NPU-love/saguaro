# REVIEW-RESULT - p5-conv-identity (continuation identity + mode in the engine; pick_slot deleted)

VERDICT: FIX-FIRST

Reviewed `git diff a8b29c9a0f367beb47a79b93ac101de18970824b..HEAD` (33 files, +1905 / -407; the report's own
file excluded, +1677 / -407 as the REPORT says) against PLAN-p5-conv-identity.md and REPORT-p5-conv-identity.md,
base p5-engine-client (`a8b29c9a0f`, re-review MERGE).  Six commits, one per step plus the report; named-path
commits, no attribution lines, working tree clean.  CPU only throughout this review: no GPU built or run, no
engine, no `nvidia-smi` (the GPU work owed to the manager is listed at the end).

The change is sound in its main strokes: `conv_identity.hpp` is a faithful port of the deleted `pick_slot`'s
order (verified rule-by-rule against the base: the spreading order, `fills_hole`, the held-prefix threshold,
the least-busy-group + edited step, the empty-before-held then LRU tie-break, and `_held_of` / `_edited_prefix`
verbatim), the wire schema leads the codecs (verified in sync), and the fakes were rewritten consistently.
The verdict is FIX-FIRST on one correctness regression the switch opened (F1 below) - a silent output-corruption
path the base code did not have - plus two lower behaviour regressions against the base (F2, F3).  The fixes
are small; nothing else blocks.

## Findings by severity

### F1 (medium, correctness regression - the blocker): a consumer that leaves before its BPLACE is read leaves the placed slot's queue stale; the next requests on that slot answer with the orphan's tokens

The base knew the slot before the send: `pick_slot` claimed it, the driver drained `slot_q[slot]`
(base serve/qfn_engine.py:2523-2524, `while not self.slot_q[slot].empty(): get_nowait()`), then sent
`BGEN <slot> ...`.  Any early exit then rode the finally: `_drain_control("BADM")` -> BADM 1 -> phase
"slot" -> `_release_slot_when_done`, whose wait collects the slot's queue to its BDONE - so the orphan's
lines were always cleaned before the slot was reusable.

The new flow sends BGEN slot-less and learns the row only from BPLACE, which `_control`'s BPLACE branch
(serve/qfn_engine.py:2115-2153) reads and books.  If the consumer leaves while `_control` is suspended on a
heartbeat yield before BPLACE arrives, the line is later consumed **unprocessed** by the finally's
`_drain_control("BADM")` (serve/qfn_engine.py:2168-2190 - it has no BPLACE branch), so `live["slot"]` stays
None, the early-exit recovery (serve/qfn_engine.py:2802-2804) is a no-op, `slot` stays None, and the finally's
`if slot is not None:` block - the only thing that would drain the queue - is skipped.  The orphan then runs
to completion on the placed slot (no STOP reaches it: the `_control` that would send one is closed), its
BRP/BRA/BT/BDONE lines pile up in `slot_q[sl]` unread, and the driver's mirror calls the slot free.  The next
request the engine places there reads the orphan's stale BRA/BT/BDONE first: its output becomes the orphan's
tokens, it "finishes" at the orphan's BDONE while its own real request still decodes, and the real lines then
corrupt the following consumer - a cascade on that slot until the queues drain.  Silent wrong output, no crash.

Reachability: BPLACE is answered at the engine's BGEN intake.  With SAGUARO_SLOT_ADMIT on (the default,
engines/qfn/src/program/generate.cpp:15892-15922) intake is prompt - `adm_lines` answers a BGEN at once even
during an in-flight read (generate.cpp:21003-21015) - so the window is milliseconds and a heartbeat yield
landing inside it is not realistic.  With slot admission **off** (`SAGUARO_SLOT_ADMIT=0`, or the auto-off
reasons at generate.cpp:15915-15922), a BGEN waits behind the in-flight old-way request on the main loop, so
the window is that request's whole read + decode (seconds to minutes); a client disconnect landing on a
heartbeat yield in it is a realistic production event.  The BPLACE branch's own comment
(serve/qfn_engine.py:2146-2153) claims "a consumer that left early rides `_release_slot_when_done`" - true
for phases "slot"/"queued", but not for this phase-"admit"-with-unknown-slot case, which is exactly the case
the base handled and this switch dropped.  No test covers it: the fakes answer BPLACE within 0.02 s
(REPORT deviation 5), far under any heartbeat cadence, so the window is never exercised.  The REPORT's
deviation 4 reasoned about this window's claim-leak half (fixed, via `live["slot"]`) but the fix only works
when BPLACE was read; the drain half went with the deleted pre-send drain.

Fix direction (small): share the BPLACE booking between `_control` and `_drain_control` - extract the BPLACE
branch's body into a helper and call it from both - so a BPLACE consumed by the drain stamps `live["slot"]`
and claims the row, the existing recovery then sets `slot`, and the BADM-1 path rides
`_release_slot_when_done` (BSTOP is a no-op on a finished request; the wait collects the orphan's lines to
its BDONE and releases).  A test worth adding: a fake that answers BPLACE only after a delay longer than the
driver's heartbeat, with a consumer leaving at a heartbeat in between, then a second request on the same slot
asserting it gets its own tokens.

### F2 (low, race, metrics-only): the turn record's mode/tier are read from shared driver state after the ctl lock is released

serve/server.py:12617-12620 (`QfnEngine._admission_wait` override): `bp = getattr(self, "_bplace", None) or {}`
feeds `turn_fact(slot=slot, mode=..., tier=...)`.  This runs after `generate_batched` released the ctl lock
(serve/qfn_engine.py:2651, before the `yield from self._admission_wait(...)` at 2654) - outside the
admission-window serialisation the `_bplace` / `_adm_live` / `_adm_conv` trio relies on (the trio's writes and
BPLACE-branch reads are all under ctl, which is sound).  A concurrent request can take the ctl, reset
`_bplace = None` (serve/qfn_engine.py:2588) and answer its own BPLACE before this request's `turn_fact` reads
it: the turn record then carries None or the other request's mode/tier.  The window is nanoseconds of
instructions (the reader needs ~5 ops, the writer ~50 plus two `slot_cv` acquisitions) and needs a preemption
to lose the race; the consequence is a mislabelled metrics record, never a request failure.  Fix: stamp
mode/tier onto the per-request `live` record in the BPLACE branch (as `live["slot"]` already is) and read them
from there in the override.

### F3 (low, behaviour change vs the base, UI bookkeeping): an anonymous admission leaves the previous conversation stamped on the slot

serve/qfn_engine.py:2141-2144: `conv = getattr(self, "_adm_conv", None); if conv is not None:
self.slot_conv[sl] = conv`.  The base set it unconditionally (base serve/qfn_engine.py:2537,
`self.slot_conv[slot] = (sampling or {}).get("_conv_id")` - None for an anonymous request).  An anonymous
request admitted on a slot that previously held conversation X leaves X stamped; when the anonymous request's
BDONE stamps `slot_held[sl]` with its own tokens, `holds_conversation(X)` (serve/qfn_engine.py:3071-3072:
`slot_conv[b] == conv_id and slot_held[b]`) returns True - the Monitor's Context panel claims X is still held
(its context counted in Used, its row's Cache column filled) when the slot no longer holds it.  One-line fix:
stamp unconditionally (`self.slot_conv[sl] = conv`), as the base did.  The rewritten
`test_a_bplace_without_a_conv_names_only_the_row_mode_and_tier` misses this: it asserts `slot_conv[1] is None`
on a fresh driver where the slot was never stamped.

### F4 (nit, robustness): `slot = self._bplace["slot"]` has no range check

serve/qfn_engine.py:2646.  The BPLACE branch guards its booking with `0 <= sl < len(self.slot_busy)`
(2132), but the send path takes the row as given: an out-of-range slot would IndexError the request thread
instead of a clean EngineDied.  The engine cannot emit one (it places only its own rows, and the disambiguation
at generate.cpp:20856-20863 keeps the old form's slot honoured), so this is defence-in-depth only - but the
booking-side guard and the use-side guard should agree.

### F5 (nit, test fidelity): test_lone_in_main's rewritten assertion pins the fake's policy, not the engine's

serve/test_lone_in_main.py:250-252: the expectation moved from `["BGEN 0 1", "BGEN 1 2", "BGEN 1 1"]` to
`[..., "BGEN 0 1"]` because the fake now places "the first free row".  The real `decide()` would answer slot 1
in that scenario - the prompt matches no held start (the held streams run past the 10-token prompt, so
`held_prefix` is 0; `edited_prefix` is below the bar), so it falls to the LRU step, and slot 1 was released
earlier (request b, 20 tokens, before request a, 400 tokens) - the same slot the base's `pick_slot` picked,
which is why the old expectation said 1.  The test's fake therefore diverges from the engine's actual rule,
and the assertion no longer pins realistic end-to-end placement.  Not a blocker - the plan mandates deleting
`pick_slot` and rewriting its tests "against the engine's answer", the driver-follows-BPLACE contract is still
pinned, and the routing properties live in test_slot_solo (held-prefix fake) and conv_identity_test - but the
fake here should mirror `decide()`'s rules (test_slot_solo's does for the held-prefix case), or this test
should drop the slot pin and keep the "stays in its slot" shape it actually verifies.

### F6 (nit, disclosure): `_park_slot` / `SLOT_PARK_S` are now caller-less and not in the report's vestigial list

serve/qfn_engine.py:2316-2333.  The ERR BGEN path no longer parks (the engine places; there is no slot to
park), so `_park_slot` has no callers - the same category as the items in the REPORT's deviation 3
(`reserved`, `reused0`, `keep_slot_for_next`, `drop_kept_slots`, `slot_kept`, `_next_pass.on`, `take_spill`,
all verified caller-less), but it is not listed there.  Dead code, no behaviour; a one-word addition to the
disclosure list would close it.

### Info

- The REPORT's commit table says `feff647d0`; the actual hash is `ffeff647d0` (typo only).
- Plan item 4's "same reuse as today on the recorded agent fixtures (a test that compares reused-token counts
  old vs new)" landed as a comparison inside conv_identity_test (decide()'s `reused` against hand-computed
  old-rule values over the plan's agent fixtures), not as a replay of
  serve/fixtures/qwen4-batch-reads-20261205.txt - REPORT deviation 2.  I verified the premise: that fixture
  records each admission's reused count without its prompt (e.g. "72437 prompt tokens (72308 reused)"), so
  neither the old nor the new match can be recomputed from it, and the old driver-side matcher is deleted by
  this plan.  The item is met in substance; the fixture source deviates as disclosed.  Flagged here so the
  manager can judge whether a literal .txt replay is wanted (it would need a new recording with prompts).
- The review brief's generated-file rule ("serve/qfn_engine.py changed only via source + generator"): in this
  worktree serve/qfn_engine.py declares itself the source ("This file is the source: edit it directly",
  serve/qfn_engine.py:3); no generator for it exists here (`tools/saguaro/extract_qfn_engine.py` and
  `engines/qfn/serve/server.py` are not in the tree), and history shows it has always been edited directly.
  The generated artefacts of this change are the wire codecs - serve/wire/wire_gen.py,
  runtime/wire/wire_gen.{hpp,cpp} and docs/WIRE.md from wire/schema.toml via tools/wire/gen.py - and they are
  in sync: `tools/wire/gen.py --check` green (47 messages, sha256:701ffa93...).

## Checks performed (the brief's list)

- **Correctness bugs**: F1-F4 above.  The decision library itself was verified rule-by-rule against the base
  `pick_slot` (spreading order and `fills_hole`, the held-prefix threshold `>= (groups > 1 ? 512 : 1)`,
  first-on-ties everywhere the base's `max`/`min` were first-on-ties, `_held_of` and `_edited_prefix` verbatim,
  the LRU/empty-before-held tie-break); `conv_place`'s old-vs-new-form disambiguation is sound for every shape
  the driver and the tools send (a slotless BGEN with or without keys, a BGENI with the embeddings file, the
  busy-case `BGEN -1` re-entering the old way, the already-placed line re-entering it), and the engine's key
  parsers skip the new conv=/gt= keys (adm_parse, generate.cpp:20763-20800; the GEN parser's unknown-key skip,
  generate.cpp:25453).
- **Behaviour with the feature OFF**: this plan has no runtime flag - the switch is unconditional by design
  (item 2).  What must not change does not: the solo GEN/GENI path is untouched (`conv_place` reacts only to
  the "BGEN "/"BGENI " prefixes, generate.cpp:20847-20849); a slot-named BGEN (the old form, sent directly by
  tools/qwen4/restore_check.py and tools/test_bench.py) is honoured as before; everything downstream of the
  intake parses the rewritten old-form line unchanged.
- **Locks**: the BPLACE branch takes `slot_cv` without holding it (serve/qfn_engine.py:2133); the lock order
  stays ctl -> slot_cv everywhere (the room-wait releases ctl before taking slot_cv, 2529-2536; the finally
  releases ctl before `_release_slot_when_done`, 2815-2816); no nested acquire of a non-reentrant lock is
  introduced.  The `_bplace`/`_adm_live`/`_adm_conv` trio is written and read under the ctl lock except for
  F2's one post-release read.
- **Threads / stdout line interleaving**: BPLACE goes out through `protocol_printf` (one write(2) per line,
  engines/qfn/include/strata/platform/protocol_out.hpp:109) and precedes the BQ/BADM/answer lines at intake
  (generate.cpp:20923 before 20936 and 24927), so line order on the control channel is preserved; the
  engine-log placement line goes to stderr (a separate stream); the driver's prints carry flush=True.
- **Generated files**: see Info above - the wire codecs verified in sync; serve/qfn_engine.py is this repo's
  source.
- **Tests really exercise the change**: conv_identity_test (64 checks: the plan's fixtures - agent turns, a
  resumed turn after a tool call, a fork, a new chat with the same system prompt, three interleaved agents,
  restart, LRU cap, forget_slot, held/edited prefix rules, ARCH 1.1's placement properties - and the old-vs-new
  reused comparison); test_qfn_slot_alloc rewritten against the engine's answer (booking, malformed and
  out-of-batch rows, the stale-booking reset, the early-exit `live["slot"]` premise); test_slot_solo (the fake
  places + answers BPLACE; the routing assertions follow); test_turn_metrics (mode/tier on the record, with a
  TESTBUSY-injected busy slot); the wire tests (bplace / conv / gt / slot-less bgen round trips, both codecs,
  the missing-required-field negative moved from slot to max_new as slot became optional - a necessary change,
  not a weakening).  The gap is F1's window: no test leaves a consumer mid-admission before BPLACE is read.
- **No paths outside the repo, no secrets**: the diff scanned clean (no /tmp, /opt, /data paths, no keys).
- **Plan conformance**: all four numbered items done (table below); no PLAN-UPDATE or RCA is named binding by
  the plan; ref/PLAN-conversation-identity.md's rules (folded in) are implemented engine-side and its four
  test cases all appear in conv_identity_test.

## Plan conformance

| # | Plan item | Status | Commit(s) |
|---|---|---|---|
| 1 | The engine owns continuation identity: the conversation matched by the engine (prefix + the wire-3 identity fields), the mode (continue / branch / new) decided there and reported back on the wire | done | ffeff647d0 (conv_identity.hpp: Table / decide / Mode - the match by prompt start + mode, the id a hint only, LIFE-I5); 509a215dda (wire: gen/geni/bgen/bgeni gain conv/gt, bgen/bgeni's slot optional, the bplace event kind 71, codecs + tests regenerated); 8bb967ed0e (generate.cpp: conv_place at the BGEN intake - both funnels - decide() + the BPLACE answer + the engine-log line); 8760c5dcab (the driver sends conv=/gt=, qfn_engine.py:2012-2021, and follows BPLACE) |
| 2 | Delete serve/qfn_engine.py's pick_slot (~QE:2965) and its tests; the server forwards and no longer places | done | 8760c5dcab (pick_slot, _held_prefix, _held_of, _edited_prefix, the slot tables and TURN_ID/EDIT_KEEPS/SLOT_PREFIX_MIN deleted; test_qfn_slot_alloc rewritten against the engine's answer; the old slot-named line form still honoured by the engine for the tools that send it) |
| 3 | Placement facts (which slot, reused tokens, mode) go to the engine log, /metrics and the context panel's existing data (no new UI rows) | done | 8bb967ed0e (the engine-log "saguaro conv:" line: slot, mode, reused, tier); 8760c5dcab (BPLACE books slot_live -> /metrics and slot_conv -> the context panel's held state; reused rides the lines that already carry it); 80e7e48b9a (the turn record gains mode/tier -> /metrics/turns; docs/USING.md).  No serve/web/* file in the diff: no new UI rows |
| 4 | Tests: engine unit tests for matching/mode on fixtures (agent turns, a branch, a new chat with the same system prompt); the serve tests that covered pick_slot rewritten against the engine's answer; the same reuse as today on the recorded agent fixtures (a test comparing reused-token counts old vs new); CPU only | done (one disclosed deviation - the reused-comparison runs on the plan's fixtures hand-built in C++ rather than a replay of the .txt fixture, which verifiably records counts without prompts; see Info) | ffeff647d0 (conv_identity_test: 64 checks, host compiler, -Wall -Wextra -Werror clean, re-run green in step 4; includes the old-vs-new reused comparison); 8760c5dcab (test_qfn_slot_alloc rewritten, 6 OK; test_slot_solo's routing assertions follow) |

Rules checked: LIFE-I5, LIFE-I6, SCHED-3 (ref/SPEC-saguaro.md - the rules this change touches; spec.lock pins
all three to conv_identity_test, and tools/spec/trace.py --check is ok).  Also read against D-003 (the engine
owns placement), DET-6's caches-never-cross clause (the table matches by mode) and OBS-1 (the context panel's
placement facts), none of which the change touches beyond what the table lists.

## Tests run (CPU only, one module at a time)

- engines/qfn conv_identity_test, host `g++ -std=c++17 -Wall -Wextra -Werror`: 64 checks passed.
- serve.test_qfn_slot_alloc: 6 OK.
- serve.test_slot_solo + serve.test_turn_metrics: 17 OK.
- serve.test_wire_codec + serve.test_wire_handshake: 22 OK.
- tools.test_wire_cpp_codec + tools.test_wire_cpp_handshake: 2 OK (host compiler).
- serve.test_conversations: 37 OK.
- serve.test_read_rate_replay: 4 OK (the recorded fixture replays through the real driver parse).
- tools/wire/gen.py --check: up to date (47 messages, sha256:701ffa93...).
- tools/spec/trace.py --check: ok (129 DECIDED rules covered or pending).

No GPU code was built or run as a GPU binary, no engine, no `nvidia-smi`; temp files under scratch/.

## GPU work owed to the manager (not run here, by rule - confirming the REPORT's list)

1. The engine's CUDA + HIP build of generate.cpp (conv_place, the BPLACE answer, the engine-log placement
   line), conv_identity.hpp and the regenerated runtime/wire C++: built here was the host compiler over the
   pure-decision test only (conv_identity_test).  conv_place's parsing and placement code was reviewed by eye
   in this review but has never been compiled; the card build is owed.
2. The on-card run of a real BGEN intake - the engine placing requests, answering BPLACE, writing
   "saguaro conv:" - the fakes model the intake and conv_identity_test pins the decision; nothing card-side
   was exercised.  (F1's fix, if taken, changes driver-side code only; the intake side is unaffected.)
3. The frame mode's live wire-3 end-to-end - bplace / conv / gt are in the schema and the engine's intake
   writes BPLACE, but no engine speaks wire 3 yet (future work, as step 2 recorded it).