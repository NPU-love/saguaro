# REVIEW-RESULT - p5-conv-identity re-review (continuation identity + mode in the engine; pick_slot deleted)

VERDICT: MERGE

This is the re-review of `git diff a8b29c9a0f367beb47a79b93ac101de18970824b..HEAD` (base p5-engine-client
`a8b29c9a0f`; HEAD `4403d8b297`) after the coder addressed the previous review's FIX-FIRST findings.  The
previous review (commit `3b3f7a5ef8`) was FIX-FIRST on F1 (a correctness regression) plus F2/F3 (low) and
F4/F5/F6 (nits) and three Info items.  The coder fixed all six (commits `f4d2f3038d`, `de5772f20d`,
`cba00a5791`, `ae905fc75e`, `54e3af9ddd`, `0b62a8ef71`) and wrote FIX-REPORT.md (`4403d8b297`); the fix
diff is `3b3f7a5ef8..HEAD`, 7 files, +238 / -55 (report excluded).  I re-verified every fix against the
current tree and re-ran the plan's tests CPU-only.  All six findings are genuinely closed, no new blocking
issue appears, and all four plan items are done.  Verdict MERGE.

CPU only throughout this review: no GPU code built or run as a GPU binary, no engine, no `nvidia-smi` (the
cards served other work, by rule).  The GPU work owed to the manager is listed at the end; the fixes are
driver-side only and leave the engine's intake side (conv_place, the BPLACE answer) untouched, so that list
is unchanged from the previous review and the REPORT.

## The fixes, verified (file:line)

### F1 (the blocker - a consumer that left before its BPLACE was read left the placed slot's queue stale) - CLOSED

The fix takes the previous review's direction verbatim: the BPLACE booking is shared between the two readers
of the control line.  The branch body is extracted into `_book_bplace_line` (serve/qfn_engine.py:2133) and
called from `_control`'s BPLACE branch (serve/qfn_engine.py:2115-2119) and from `_drain_control`'s new BPLACE
branch (serve/qfn_engine.py:2203-2209).  A BPLACE the finally's drain consumes now still stamps `live["slot"]`
and claims the row, so the existing early-exit recovery (serve/qfn_engine.py:2834-2836) hands the row to the
finally, the BADM-1 path (serve/qfn_engine.py:2830-2831) sets phase "slot", and `_release_slot_when_done`
(serve/qfn_engine.py:2882) collects the orphan's slot lines to its BDONE.

I verified the load-bearing facts independently:

- **The drain stops at BADM in the realistic window.**  The realistic F1 window is slot admission OFF, where
  a slot-less BGEN is placed by `conv_place` at the old way's block top (engines/qfn/src/program/generate.cpp:
  24914) and the old way emits `BADM <slot> <cont>` at the end of the admission (generate.cpp:29576, with
  `admit_slot` set at generate.cpp:24929).  So the drain (`until="BADM"`, serve/qfn_engine.py:2829) does stop
  at this request's BADM and phase becomes "slot".  (With slot admission ON, `adm_decide` always answers BQ
  first - generate.cpp:20973 - and `_control` returns on BQ 1 into the "queued" phase, so the phase-"admit"
  window is the slot-admit-off one.)
- **The booking cannot stamp the wrong request's live record.**  `_book_bplace_line` reads the shared
  `_adm_live` (serve/qfn_engine.py:2160), but both call sites run while the request holds the ctl lock: the
  finally's drain (serve/qfn_engine.py:2829) runs before `if holding: self.ctl.release()` (serve/qfn_engine.py:
  2847-2848), and every send resets `_bplace`/`_adm_live` under that same lock (serve/qfn_engine.py:2606-2607).
  A concurrent request cannot take ctl, send, or overwrite `_adm_live`/`_bplace` during the drain.
- **The booking is the original's, verbatim, locks unchanged.**  The extracted helper keeps the base BPLACE
  branch's structure exactly (`slot_busy`/`slot_claims` under `slot_cv`; `slot_live`/`slot_conv`/`slot_kept`/
  `slot_held`/`logctx` outside it) - the lock order stays ctl -> slot_cv, no nested acquire of a non-reentrant
  lock is introduced.  The only additions are F2's `live["mode"]/["tier"]` and F3's unconditional `slot_conv`.
- **The base's finally is structurally identical** (base serve/qfn_engine.py:2729-2808 vs HEAD 2818-2900), so
  the drain-timeout edge (phase stays "admit", the else branch at serve/qfn_engine.py:2896 frees the row without
  a BDONE wait) is pre-existing, not a regression the fix introduced; the fix is a strict improvement over the
  pre-fix state, where the BPLACE was consumed unprocessed and nothing was recovered at all.
- **Tests.**  `serve/test_qfn_slot_alloc.py` `TheDrainBooksWhatControlReads` (the drain books what `_control`
  would - `_bplace`, `live["slot"]`, `live["mode"]/["tier"]`, the claim, `slot_live`, `slot_conv`, `slot_held`;
  a malformed BPLACE rides the drain unbooked) and `serve/test_slot_solo.py` `LateBplace` (end to end: a fake
  answering the first BGEN's BPLACE only after 1.0 s, the driver heartbeat shortened to 0.2 s so the consumer
  leaves mid-admission, then the second request on the same slot asserting its own tokens `[11, 12, 13]`, never
  the orphan's `[901, 902, 903]`, and an empty slot queue).  I re-ran both: `TheDrainBooksWhatControlReads` 2 OK,
  `LateBplace` 3/3 stable across runs.

### F2 (low - the turn record's mode/tier were read from shared `_bplace` after the ctl lock was released) - CLOSED

`_book_bplace_line` stamps `live["mode"], live["tier"]` onto the per-request live record beside `live["slot"]`
(serve/qfn_engine.py:2163-2166), and `QfnEngine._admission_wait`'s override reads them from there
(serve/server.py:12617-12622, `fact(slot=slot, mode=live.get("mode"), tier=live.get("tier"))`) instead of the
shared `_bplace`.  The `live` the override receives is this request's own record (serve/qfn_engine.py:2686
passes the local `live`, the same object `_adm_live` points at), stamped under ctl before BQ 1 returns, so the
post-release read is now race-free.  The send-side `_bplace` reads (the `ask()` closure, the None check, the
slot assignment) stay - they run under ctl before its release.  `serve.test_turn_metrics` 14 OK still asserts
the record carries BPLACE's mode/tier (`("new", "none")` through the real Service).

### F3 (low - an anonymous admission left the previous conversation stamped on the slot) - CLOSED

`_book_bplace_line` stamps `self.slot_conv[sl] = conv` unconditionally (serve/qfn_engine.py:2168-2169; conv is
None for an anonymous request), as the base did (base serve/qfn_engine.py:2537).  `holds_conversation`
(serve/qfn_engine.py:3094-3106) reads `slot_conv[b] == conv_id and slot_held[b]`, so an anonymous admission no
longer leaves the Monitor's Context panel claiming the slot still holds the previous conversation.  The test
that pinned the miss now stamps a previous conversation on the slot first (`e.slot_conv[1] = 9`) and asserts the
overwrite to None (serve/test_qfn_slot_alloc.py `test_a_bplace_without_a_conv_names_only_the_row_mode_and_tier`).

### F4 (nit - the use side took the engine's row without the booking side's range guard) - CLOSED

The send path now takes the same range guard: `slot = self._bplace["slot"]` followed by
`if not 0 <= slot < len(self.slot_busy): raise EngineDied(...)` (serve/qfn_engine.py:2670-2678), so an
impossible line ends the request with a clean EngineDied instead of an IndexError on the request thread.  This
is defence in depth - a real engine places only its own rows (conv_place inserts a slot it decided on, and the
old-form disambiguation honours a tool's slot-named line) - and the FIX-REPORT discloses that no test drives an
impossible line.  Acceptable as scoped.

### F5 (nit - test_lone_in_main's fake pinned its own first-free policy, not decide()'s answer) - CLOSED

The fake now mirrors `decide()`'s LRU step: a `last_used` per slot (0 until first use), stamped when a request
ends (the engine's `slot_used`, which generate.cpp's conv_place reads), and placement takes the free slot with
the oldest last use, ties the first in natural order (`min(free, key=lambda s: last_used[s])`,
serve/test_lone_in_main.py:61-66, 105-108) - `min` is first-on-ties, matching decide()'s "replace only on a
strictly smaller `used`".  The expectation returns to the base's pin `["BGEN 0 1", "BGEN 1 2", "BGEN 1 1"]`
(serve/test_lone_in_main.py:255-263): in that scenario the prompt matches no held start, so the LRU step takes
the slot released earlier (b, 20 tokens, before a's 400) - slot 1, the slot the base's `pick_slot` picked.  I
traced the LRU walk and it reproduces decide()'s answer; `serve.test_lone_in_main` 8 OK.

### F6 (nit - `_park_slot` / `SLOT_PARK_S` caller-less and undisclosed) - CLOSED

REPORT-p5-conv-identity.md deviation 3 now lists `_park_slot` / `SLOT_PARK_S` (REPORT-p5-conv-identity.md:
194-198).  I confirmed the claim: the only occurrences are the definition and its internals
(serve/qfn_engine.py:2338-2355) - no caller anywhere in serve/, models/ or tools/ (the ERR BGEN path waits for
a slot at the loop head instead of parking).  Disclosure, not removal, the same category as the items already
listed.

### The three Info items - no change, reasons verified

- **The commit-table typo**: confirmed absent - the report carries the correct 10-char `ffeff647d0` in both
  places; the 9-char string the previous review quoted is a substring of it.  Nothing to fix.
- **Plan item 4's `.txt` fixture replay**: stands as REPORT deviation 2.  I re-confirmed the premise - the
  previous review verified serve/fixtures/qwen4-batch-reads-20261205.txt records each admission's reused count
  without its prompt, so neither the old nor the new match can be recomputed from it, and the old driver-side
  matcher is deleted by this plan.  The item is met in substance (conv_identity_test's old-vs-new `reused`
  comparison over the plan's agent fixtures); the literal replay would need a new recording with prompts and is
  the manager's call.  Flagged below, not a blocker.
- **The generated-file rule**: confirmed - `engines/qfn/serve/server.py` and `tools/saguaro/extract_qfn_engine.py`
  are not in this worktree and serve/qfn_engine.py declares itself the source (serve/qfn_engine.py:3), so it is
  edited directly here, as history shows.  The generated artefacts of this change are the wire codecs
  (serve/wire/wire_gen.py, runtime/wire/wire_gen.{hpp,cpp}, docs/WIRE.md from wire/schema.toml via
  tools/wire/gen.py) - untouched by these fixes and verified in sync (`tools/wire/gen.py --check` green, 47
  messages, sha256:701ffa93...).

## Checks performed (the brief's list)

- **Correctness bugs**: none new.  The six fixes are verified above.  I re-checked the two defensive EngineDied
  raises the F4 guard sits beside (serve/qfn_engine.py:2667-2669, 2671-2678): both are unreachable with a real
  engine (conv_place answers BPLACE for every placed BGEN; a slot-named BGEN is the tools' direct line, not the
  driver's), so the finally's drain waiting out its 300 s timeout on such a line is a broken-engine-only path -
  noted as an observation below, not a finding.
- **Behaviour with the feature OFF**: this plan has no runtime flag - the switch is unconditional by design
  (item 2 mandates deleting `pick_slot`).  What must not change does not, and the fixes touch only driver-side
  code (the engine's intake side is untouched): the solo GEN/GENI path is unchanged, a slot-named BGEN (the old
  form, sent directly by tools/qwen4/restore_check.py and tools/test_bench.py) is still honoured, and everything
  downstream of the intake parses the rewritten old-form line unchanged.
- **Locks**: the extracted `_book_bplace_line` keeps the base BPLACE branch's locking verbatim - `slot_busy`/
  `slot_claims` under `slot_cv`, the rest outside; the order stays ctl -> slot_cv (the finally's drain at
  serve/qfn_engine.py:2829 runs before the ctl release at 2847-2848).  No nested acquire of a non-reentrant lock
  is introduced.  The `_bplace`/`_adm_live`/`_adm_conv` trio is written and read under ctl on every path now
  (F2 removed the one post-release read of `_bplace`).
- **Threads / stdout line interleaving**: unchanged by the fixes (driver-side only).  BPLACE still goes out
  through `protocol_printf` (one write(2) per line) and precedes the BQ/BADM lines at intake, so control-channel
  line order is preserved; the engine-log placement line goes to stderr.
- **Generated files**: the wire codecs are in sync (`gen.py --check` green); serve/qfn_engine.py is this repo's
  source (no generator in the tree), edited directly as it always has been.
- **Tests really exercise the change**: conv_identity_test (64 checks - the plan's fixtures, the old-vs-new
  reused comparison, ARCH 1.1's placement properties); test_qfn_slot_alloc rewritten against the engine's answer
  plus the two new drain tests; test_slot_solo's routing assertions plus LateBplace (the F1 window end to end);
  test_turn_metrics (mode/tier on the record); test_lone_in_main's fake now mirrors decide()'s LRU; the wire
  tests (bplace / conv / gt / slot-less bgen round trips, both codecs).  No assertion weakened: the wire's
  missing-required-field negative moved from slot to max_new as slot became optional (necessary, per the previous
  review), and the F3 test was strengthened (it now pins the overwrite, not a never-stamped slot).
- **No paths outside the repo, no secrets**: the diff scanned clean - no /tmp, /opt, /data, /home paths in code
  (the only hits are test-local tempfile/log paths and the `kTurnToken` constant), no keys or credentials.
- **Plan conformance**: all four numbered items done (table below); no PLAN-UPDATE or RCA is named binding by the
  plan; ref/PLAN-conversation-identity.md's rules (folded in) are implemented engine-side and its four test cases
  appear in conv_identity_test.

## Plan conformance

| # | Plan item | Status | Commit(s) |
|---|---|---|---|
| 1 | The engine owns continuation identity: the conversation matched by the engine (prefix + the wire-3 identity fields), the mode (continue / branch / new) decided there and reported back on the wire | done | ffeff647d0 (conv_identity.hpp: Table / decide / Mode - the match by prompt start + mode, the id a hint only, LIFE-I5); 509a215dda (wire: gen/geni/bgen/bgeni gain conv/gt, bgen/bgeni's slot optional, the bplace event kind 71, codecs + tests regenerated); 8bb967ed0e (generate.cpp: conv_place at the BGEN intake - both funnels - decide() + the BPLACE answer + the engine-log line); 8760c5dcab (the driver sends conv=/gt=, serve/qfn_engine.py:2016-2021, and follows BPLACE) |
| 2 | Delete serve/qfn_engine.py's pick_slot (~QE:2965) and its tests; the server forwards and no longer places | done | 8760c5dcab (pick_slot, _held_prefix, _held_of, _edited_prefix, the slot tables and TURN_ID/EDIT_KEEPS/SLOT_PREFIX_MIN deleted - only comments name them now; test_qfn_slot_alloc rewritten against the engine's answer; the old slot-named line form still honoured by the engine for the tools that send it) |
| 3 | Placement facts (which slot, reused tokens, mode) go to the engine log, /metrics and the context panel's existing data (no new UI rows) | done | 8bb967ed0e (the engine-log "saguaro conv:" line: slot, mode, reused, tier); 8760c5dcab (BPLACE books slot_live -> /metrics and slot_conv -> the context panel's held state; reused rides the lines that already carry it); 80e7e48b9a (the turn record gains mode/tier -> /metrics/turns; docs/USING.md).  No serve/web/* file in the diff: no new UI rows |
| 4 | Tests: engine unit tests for matching/mode on fixtures (agent turns, a branch, a new chat with the same system prompt); the serve tests that covered pick_slot rewritten against the engine's answer; the same reuse as today on the recorded agent fixtures (a test comparing reused-token counts old vs new); CPU only | done (one disclosed deviation - the reused-comparison runs on the plan's agent fixtures hand-built in C++ inside conv_identity_test rather than as a replay of the .txt fixture, which verifiably records counts without prompts; REPORT deviation 2, flagged for the manager below) | ffeff647d0 (conv_identity_test: 64 checks, host compiler, -Wall -Wextra -Werror clean, re-run green here; includes the old-vs-new reused comparison); 8760c5dcab (test_qfn_slot_alloc rewritten; test_slot_solo's routing assertions follow); f4d2f3038d / 54e3af9ddd (the F1 drain tests, test_lone_in_main's LRU fake) |

Rules checked: LIFE-I5, LIFE-I6, SCHED-3 (ref/SPEC-saguaro.md - the rules this change touches; spec.lock pins all
three to conv_identity_test, spec.lock:54-58, and tools/spec/trace.py --check is ok with all three covered).
Also read against D-003 (the engine owns placement), DET-6's caches-never-cross clause (the table matches by
mode, conv_identity.hpp:113) and OBS-1 (the context panel's placement facts), none of which the change touches
beyond what the table lists.

## Observations (not findings - no action required to merge)

- **A broken engine's impossible line would stall the finally's drain for its 300 s timeout.**  If the engine
  answered a BGEN with a BPLACE `_control` then returned on (BADM) but the row was unusable - the None-BPLACE
  EngineDied (serve/qfn_engine.py:2667-2669) or F4's out-of-range guard (serve/qfn_engine.py:2671-2678) - phase
  is still "admit" in the finally, so the drain (serve/qfn_engine.py:2829) waits for a BADM the request already
  consumed, up to 300 s, holding the ctl lock.  Both raises are unreachable with a real engine (conv_place
  answers BPLACE for every placed BGEN; the all-busy case answers ERR BGEN:, the #1994 retry's ValueError, not
  these), so this is defence-in-depth-only and the request still ends with a clean 503.  A future tightening
  could set phase "none" before those raises so the drain is skipped; out of this plan's scope.
- **The `.txt` fixture replay (plan item 4)** would need a new recording that carries each admission's prompt,
  not just its reused count; the existing fixture cannot support it and the old driver-side matcher is deleted by
  this plan.  The item is met in substance by conv_identity_test.  Flagged for the manager to judge whether a
  literal replay is wanted.

## Tests run (CPU only, one module at a time)

- engines/qfn conv_identity_test, host `g++ -std=c++17 -Wall -Wextra -Werror`: **64 checks passed** (the plan's
  engine unit test; clean under -Wall -Wextra -Werror).
- serve.test_qfn_slot_alloc: **8 OK** (the rewritten booking tests + the two new F1 drain tests).
- serve.test_slot_solo: **4 OK** (incl. LateBplace, the F1 window end to end; re-run 3/3 stable).
- serve.test_turn_metrics: **14 OK** (the F2 path through the real Service, asserting the record's mode/tier).
- serve.test_lone_in_main: **8 OK** (the F5 LRU fake).
- serve.test_wire_codec: **11 OK**; tools.test_wire_cpp_codec: **1 OK** (the generated C++ wire compiles and
  round-trips bplace / conv / gt / the slot-less bgen on the host compiler).
- serve.test_conversations: **37 OK** (the server-side continuation identity).
- tools/wire/gen.py --check: **up to date** (47 messages, sha256:701ffa93...).
- tools/spec/trace.py --check: **ok** (129 DECIDED rules covered or pending; LIFE-I5 / LIFE-I6 / SCHED-3 covered).

No GPU code was built or run as a GPU binary, no engine, no `nvidia-smi`; temp files under scratch/ (gitignored).

## GPU work owed to the manager (not run here, by rule - unchanged from the REPORT and the previous review)

The fixes are driver-side only (serve/qfn_engine.py, serve/server.py, the serve tests, the reports); the
engine's intake side - conv_place, the BPLACE answer, the engine-log placement line - is untouched, so the list
stands:

1. The engine's **CUDA + HIP build** of generate.cpp (conv_place, the BPLACE answer, the engine-log placement
   line), conv_identity.hpp and the regenerated runtime/wire C++: built here was the host compiler over the
   pure-decision test only (conv_identity_test, 64 checks) and the wire codec test.  The card build and the
   on-card run of a real BGEN intake - the engine placing requests, answering BPLACE, writing "saguaro conv:" -
   remain owed; nothing card-side was exercised.
2. The **frame mode's live wire-3 end-to-end** - bplace / conv / gt are in the wire schema and the engine's BGEN
   intake writes BPLACE, but no engine speaks wire 3 yet, so the frame mode has no live peer (the text-line
   protocol BGEN/BPLACE is what QE and the fakes run).  Future work, as step 2 recorded it.