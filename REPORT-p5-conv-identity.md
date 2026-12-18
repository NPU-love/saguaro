# REPORT-p5-conv-identity.md

P5 item 5 (ref/PLAN-migration.md `### P5` item 5; PLAN-p5-conv-identity.md): **continuation identity
+ mode in the engine; pick_slot deleted.**  The engine owns which conversation a request continues and
the slot it runs in: a request's BGEN names no row, the engine matches the conversation by the
prompt's start (the wire-3 `conv=`/`gt=` identity fields, LIFE-I5), decides its mode
(continue / branch / new, LIFE-I6), places it, and answers `BPLACE <slot> <mode> <tier> [conv=<id>]`.
`serve/qfn_engine.py`'s `pick_slot` and its routing tables are deleted; the driver follows the
engine's BPLACE.  Placement facts (which slot, reused tokens, mode) reach the engine log,
`/metrics/turns` and the context panel's existing data.  Base: p5-engine-client (re-review MERGE,
`a8b29c9a0f`).  CPU only - no GPU built or run, no engine, no `nvidia-smi`.

Commits (base `a8b29c9a0f`):

| commit | what |
|---|---|
| `ffeff647d0` | step 1 - `conv_identity.hpp`: the continuation identity + placement as a pure decision library, + its 64-check test, + the CMake seat, + spec.lock pins |
| `509a215dda` | step 2 - the wire schema carries `conv`/`gt` (gen/geni/bgen/bgeni) and the `bplace` placement report (kind 71); codecs + tests regenerated |
| `8bb967ed0e` | step 3 - generate.cpp's BGEN intake places (`conv_place`) and answers BPLACE; the engine-log placement line |
| `8760c5dcab` | step 4 - the driver follows the engine: BGEN names no slot, `_control` books BPLACE, `pick_slot` deleted; the fakes place + answer BPLACE; `test_qfn_slot_alloc` rewritten; the early-exit claim leak fixed |
| `80e7e48b9a` | step 5 - the turn record carries BPLACE's `mode`/`tier` (`/metrics/turns`); docs/USING.md |
| (this report) | committed past the shared exclude, the house way |

Diff `a8b29c9a0f..HEAD`: 32 files, +1677 / -407.

## What changed (files)

**Step 1 - the decision library** (`ffeff647d0`, 4 files, +761 / -3)

- **engines/qfn/include/strata/program/conv_identity.hpp** (new, 382 lines) - header-only, no
  device / clock / env: `decide()` is `pick_slot`'s order over the engine's own state (the
  conversation's mode first, then the pipelined groups' spreading - a hole below a busy slot of the
  group first, #793; the longest held start, the turn-checkpoint rule of #2518; the fewest-busy group
  then an edited chat's own slot; an empty slot before evicting a held one; then the least recently
  used), with the mode (continue / branch / new) decided from the match, and every slot busy a wait,
  never a refusal (SCHED-3).  The conversation table is an LRU of 64 keyed by `hist_len` + an FNV-1a
  hash of the prompt's key bytes; the server's `conv=` id is a lookup hint and display key only, never
  the match (LIFE-I5 - two chats sharing only the system prompt match nothing, the 11-20 fix).  Its
  `held_prefix` is QE's `_held_of` rule verbatim (conv_identity.hpp:182's "QE's `_held_of`, the
  engine's own rule"; the same turn checkpoint at the last `kTurnToken=248045`).
- **engines/qfn/src/program/conv_identity_test.cpp** (new, 371 lines) - 64 checks walking the plan's
  fixtures by hand over the server's own token shapes (serve/test_conversations.py): agent turns, a
  resumed turn after a tool call, a fork, a new chat with the same system prompt, three interleaved
  agents, the id surviving a restart, the LRU cap, `forget_slot`, `held_prefix` / `edited_prefix`'s own
  rules, and ARCH 1.1's placement properties.  `-Wall -Wextra -Werror` clean on the host compiler.
- **engines/qfn/CMakeLists.txt** - the test seat joins `admit_reuse_test`'s in SAGUARO_BUILD_TESTS.
- **spec.lock** - LIFE-I5, LIFE-I6 and SCHED-3 pinned to the test (the pending list only shrinks).

**Step 2 - the wire** (`509a215dda`, 7 files, +320 / -44)

- **wire/schema.toml** - gen/geni/bgen/bgeni (kinds 20-23) gain `conv` and `gt` as optional i64
  fields; bgen/bgeni's `slot` becomes optional (the engine places); the new engine->server event
  `bplace` (kind 71): `BPLACE <slot> <mode> <tier> [conv=<id>]`.
- **runtime/wire/wire_gen.{hpp,cpp}**, **runtime/wire/tests/wire_gen_test.cpp**,
  **serve/wire/wire_gen.py**, **serve/test_wire_codec.py**, **docs/WIRE.md** - the regenerated codecs
  and their tests (the round trip picks bplace / conv / gt / the slot-less bgen up; the C++ test gains
  the engine-placed bgen and bplace round trips).

**Step 3 - the engine places** (`8bb967ed0e`, 1 file, +118)

- **engines/qfn/src/program/generate.cpp** - `conv_place` at the BGEN intake (the top of `adm_decide`,
  the SAGUARO_SLOT_ADMIT funnel, and of the old way's block): a BGEN/BGENI that names no slot is placed
  by `decide()` and rewritten into the old slot-named form, so every consumer downstream is unchanged.
  The disambiguation from the old form is the token after `max_new`'s place (a plain integer is the old
  form's slot, honoured; a key or the ids is the engine-placed form's).  It answers BPLACE
  (generate.cpp:20923) and writes the engine-log placement line (generate.cpp:20927): "saguaro conv:
  slot N takes the request: <mode> (hint ...), <reused> of <prompt> prompt tokens served by the slot's
  state, tier <tier>".  Every slot busy: the line goes on as `BGEN -1` (the request waits, SCHED-3).

**Step 4 - the driver follows** (`8760c5dcab`, 21 files, +455 / -355)

- **serve/qfn_engine.py** - `pick_slot` and the driver's slot tables (slot_order, slot_group,
  slot_groups, slot_gs, slot_used, TURN_ID, EDIT_KEEPS, SLOT_PREFIX_MIN, _held_prefix, _held_of,
  _edited_prefix) deleted.  The BGEN/BGENI sent names no slot (qfn_engine.py:2574); `sampling_keys`
  sends `conv=`/`gt=` (qfn_engine.py:2016-2021).  `_control`'s BPLACE branch (qfn_engine.py:2115)
  books the placed row: `slot_busy`/`slot_claims` (the engine's word), `slot_live` + `live["slot"]`
  (/metrics), `slot_conv` (the context panel's held state), and the slot's stale bookings.  The
  capacity gate waits for room only; a BGEN the engine cannot place is answered `ERR BGEN:` and
  retried (#1994), never a 400.  **The early-exit claim leak fixed:** a consumer leaving at its first
  token suspended `_control` before the local `slot` was assigned, so the finally skipped the release
  and leaked BPLACE's claim; the finally now recovers the row from the per-request `live["slot"]`
  (qfn_engine.py:2802-2803).
- **models/fake/saguaro_fake.py** + 15 serve test fakes - the stand-ins place (a held-prefix /
  first-free routing mirroring `decide()`) and answer BPLACE before their BQ/BADM/answer lines; a fake
  emitting a slot's lines with ~0 delay after BPLACE carries a 0.02 s admission delay (the engine's
  prompt read modelled - see Deviations 5).
- **serve/test_qfn_slot_alloc.py** (rewritten, 265 -> 6 tests) - was `pick_slot`'s routing tests; now
  a process-less unit test driving `_control`'s BPLACE branch (the booking, the stale-booking reset,
  an out-of-batch and a malformed row ignored, the early-exit `live["slot"]` premise).
- **serve/test_slot_solo.py** - the fake places + answers BPLACE; the routing assertions follow.
- **wire/schema.toml** - bgen/bgeni's `line` now shows the engine-placed (slot-less) form (step 2 left
  it slot-named "until the switch lands"); **runtime/wire/wire_gen.hpp**, **serve/wire/wire_gen.py**,
  **docs/WIRE.md** regenerated (schema hash `sha256:701ffa93...`).

**Step 5 - the placement facts surface** (`80e7e48b9a`, 4 files, +26 / -8)

- **serve/turn_record.py** - FIELDS gains `mode` and `tier` after `slot` (schema 1: "a new field may
  be added within a schema number"); both null for an engine that reports no placement, never a guess.
- **serve/server.py** - `turn_fact` takes mode/tier; `RequestStat` carries them; the
  `QfnEngine._admission_wait` override reads the engine's placement answer (`self._bplace`) and passes
  mode/tier beside the slot; `_turn_record` puts them into the record (getattr - bookkeeping only).
- **serve/test_turn_metrics.py** - asserts `(r["mode"], r["tier"]) == ("new", "none")`.
- **docs/USING.md** - the per-turn record's example and field table document mode/tier.

The engine log already carried the facts (step 3's generate.cpp:20927 line); the context panel
already carries them in its existing data - which slot holds which conversation through `slot_conv`
(stamped on BPLACE), the reused tokens through the Conversation row's `tokens_read`, and the mode
implicitly through the row's own matching (a continue turn joins its conversation's row, a new or
branch turn takes one of its own).  No new UI row, per the plan.

## Tests run and their results (CPU only, one module at a time)

No GPU code was built or run as a GPU binary, no engine, no `nvidia-smi` - the cards served other
work, by rule.  The pure-decision C++ ran on the host compiler.

**The plan's engine unit tests** - `conv_identity_test`: **64 checks passed** (host `g++ -std=c++17
-Wall -Wextra -Werror`, step 1; re-run green in step 4).  `tools.test_wire_cpp_codec` +
`tools.test_wire_cpp_handshake`: **2 OK** (host compiler).  `tools/wire/fuzz_decode.py`: **20000
iterations clean** (the corpus is `wire.MESSAGES` - bplace is fuzzed).

**The wire library** - `serve.test_wire_codec` **11 OK**, `serve.test_wire_handshake` **11 OK**,
`serve.test_engine_client` **31 OK** (53 together); `tools/wire/gen.py --check` green (47 messages).

**The serve suite stays green** - every `serve/test_*.py` module that references the driver
(`serve/qfn_engine.py` / `StrataEngine` / `generate_batched`) - all 66 of them - was run, alone or in
small batches, all OK, no assertion weakened.  Among them the plan's own: `serve.test_qfn_slot_alloc`
(rewritten against the engine's answer, in place of `pick_slot`'s routing tests) **6 OK**;
`serve.test_slot_solo` **3 OK**; `serve.test_turn_metrics` **14 OK** (asserting the turn record's
`mode`/`tier`); `serve.test_read_rate_replay` **4 OK** (unchanged - the recorded reads replay through
the real driver parse).  The batches:

```
step 4 - the 16 touched fake modules, together:            239 OK
step 4 - 16 untouched QE modules (multi, errors,           298 OK
         control_cancel, lifeline, loop_guard, repeatable,
         vram_refusal, paul_kv_180k, read_rate, read_rate_beats,
         park_budget, mem_ledger, shutdown_inflight,
         restart_recovery, qfn_engine_stats, qfn_perreq_stats)
step 5 - conversations + qfn_turn_reuse + right_now:        72 OK
step 5 - server + context_panel:                           284 OK
step 5 - dashboard:                                        102 OK
step 6 - admit_order, read_heartbeat, vision_busy/start_    95 OK
         error/token_limit/workdir, engine_stopped,
         exit_save, parity_output, logprobs
step 6 - qfn_logctx, pool_cores, q36_config,                63 OK
         session_tmp_clean, exif_orientation,
         read_rate_per_second, read_rate_true, engine_exit_save
step 6 - ds4_restore_points, load_crash, slot_files,        98 OK
         turbo_live, turn3_reasoning_prefix,
         vision_elastic, qwen4_ui, security
step 6 - hy4_frontend, ik2_streaming, new_engines_ui,       90 OK (3 skip, pre-existing)
         qfn_vram_finish
step 6 - conv_titles_ui + tools agent_gaps + p40_sweep:     46 OK
```

`tools/spec/trace.py --check` ok (129 DECIDED rules covered or pending - the pending list only
shrank: LIFE-I5 / LIFE-I6 / SCHED-3 now land on conv_identity_test).

## GPU work owed to the manager (not run here, by rule)

- **The engine's CUDA + HIP build** of generate.cpp (conv_place, the BPLACE answer, the engine-log
  placement line), conv_identity.hpp and the regenerated runtime/wire C++ - built here is the host
  compiler over the pure-decision test only (conv_identity_test, 64 checks).  The card build and the
  on-card run of a real BGEN intake - the engine placing requests, answering BPLACE, writing "saguaro
  conv:" - remain owed.  The fakes model the intake and conv_identity_test pins the decision; nothing
  card-side was exercised.
- **The frame mode's live wire-3 end-to-end** - bplace / conv / gt are in the wire schema (step 2) and
  the engine's BGEN intake writes BPLACE (step 3), but no engine speaks wire 3 yet, so the frame mode
  has no live peer (the text-line protocol BGEN/BPLACE is what QE and the fakes run).  Future work, as
  step 2 recorded it.

## Deviations / open questions

1. **The report's tracking status.**  PLAN-p5-conv-identity.md says "REPORT-p5-conv-identity.md
   untracked"; the run instruction says write and commit it.  Committed, per the run instruction,
   force-added past the shared `info/exclude` that names this report - the house way (precedent:
   REPORT-p5-engine-client.md, REPORT-int-p5a.md, REPORT-int-14b.md, and the int-1311b report's same
   disclosed deviation).  The deviation is the tracking status only.
2. **The reused-token comparison lands engine-side, not as a fixture replay.**  PLAN item 4 asks for
   "a test that compares reused-token counts old vs new" on the recorded agent fixtures.  Reuse is now
   the engine's `conv_identity`, an explicit port of QE's `_held_of` rule (conv_identity.hpp:182; the
   same turn checkpoint at `kTurnToken=248045`), and `conv_identity_test.cpp` checks `held_prefix`'s
   own rule and `decide()`'s `reused` against the old rule's hand-computed values over the plan's
   fixtures (agent turns, a branch, a new chat with the same system prompt) - 64 checks, green.  A
   Python test on `serve/fixtures/qwen4-batch-reads-20261205.txt` is not possible: the fixture records
   each admission's reused count without its prompt (neither the old nor the new match can be
   recomputed from it), the old driver-side match (`pick_slot` / `_held_of`) is deleted by this plan,
   and rebuilding a BRA line from the recorded count and re-parsing it would be circular.  Disclosed,
   not faked.
3. **Dead / vestigial code left in place.**  `reserved` and `reused0` (serve/qfn_engine.py) are each
   assigned `None` once and never set, so their guards never fire; `keep_slot_for_next` /
   `drop_kept_slots` / `slot_kept` / `_next_pass.on` / `take_spill` have no callers anywhere in serve/
   or models/ (`pick_slot` - the only reader of `slot_kept` - is gone with this plan, so `slot_kept`
   is never set and never read for a decision); `_park_slot` / `SLOT_PARK_S` (the #1994 refusal park)
   joined that list with this plan (REVIEW-RESULT F6): the engine places now, so the ERR BGEN: path
   waits for a slot at the loop head instead of parking the refused row, and nothing calls the park.
   All pre-existing code; removing them is a larger change than this plan scopes.  Disclosed, not
   removed.
4. **A BPLACE claim cannot leak on the refusal path in practice.**  If `_control` raised an ERR after
   BPLACE had claimed the slot, the #1994 retry path would not give the claim back (the local `slot`
   is assigned only after `_control` returns).  The engine never does both - it places or it refuses,
   and the control lines are serialised under the ctl lock - and the fakes answer BPLACE only before
   their reply, so it is unreachable.  Step 4's finally fix does cover the early-exit and give-up cases
   (the placed row is recovered from `live["slot"]`).  Disclosed.
5. **The fakes' 0.02 s admission delay, and the narrow production window behind it.**  A slot queue's
   lines always end at a terminal line its consumer reads (BDONE, or BRA 0), and BPLACE does not drain
   the queue - a drain would race the pump and eat the PREVIOUS request's unread lines, the engine
   placing this request on the slot the moment its BDONE is out, before the driver thread has read it.
   A fake that emits a slot's lines with ~0 delay after BPLACE let the new request's consumer start
   reading the slot's queue before the previous request's consumer had drained it, splitting the
   previous request's tokens between the two (reproduced in serve/test_room_wait_bound.py, then clean
   3/3 with the delay).  The delay models the engine's prompt read (ms before its slot lines).  The
   same race in production needs the QE consumer's wake latency to exceed the engine's admission read
   - a narrow window; the robust fix (serialising a slot's readers) is out of this step's scope.
   Disclosed.
6. **LIFE-1 stays pending.**  Its "any tier" clause is the K/V ownership wiring
   (ref/PLAN-p3-conv-owned-kv-wiring.md), out of this plan's scope (step 1 recorded it).  The pending
   list only shrank here (LIFE-I5 / LIFE-I6 / SCHED-3 land on conv_identity_test).

## Rules checked

- No GPU, no engine, no `nvidia-smi`; every test CPU-only (the fakes, the host compiler over the
  pure-decision C++).  GPU code: the engine's CUDA + HIP build is owed to the manager, above.
- Worktree containment: relative paths only; no path outside the worktree read, listed or written;
  temp files under `scratch/` (untracked, gitignored - the commit-message drafts and the step-3
  harness live there and were never staged).
- Named-path commits (`git add <file>`), never `git add -A`; no `git stash`; no `pkill -f` /
  `pgrep -f`; no sub-agents; no questions asked (unattended); no `cd` / `cd ..`.
- The plan's test modules run alone or in small batches, one at a time; no test weakened - the fakes'
  assertions follow the engine's placement, and `test_qfn_slot_alloc` was rewritten against the
  engine's answer, not dropped.