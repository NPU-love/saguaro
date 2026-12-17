VERDICT: FIX-FIRST

# REVIEW-RESULT.md - p5-ranks local agent review (read-only; REVIEW-RESULT.md the only file written)

Reviewed `git diff ad5fbaaaa5..HEAD` (4 commits: 521613a73f server side, 1065448cbe engine side, 2c3b519fe9
tests + one policy fix, 2bda07acdf the report) against PLAN-p5-ranks.md and REPORT-p5-ranks.md. 13 files,
+1141/-51. The work is high quality and the server side is mergeable as it stands, but PLAN-p5-ranks item 2
requires "the decode slot share follow rank (SCHED rules)" and that part was deferred by the coder (its own
REPORT-p5-ranks.md:137-142, deviation 2: the weights policy ships, nothing consumes it). Under the binding
plan-conformance rule (a required item missing or deferred by the coder is FIX-FIRST, whatever the reason
given), the verdict is FIX-FIRST with one blocking finding. Everything else checked out; the findings below
are what a fix round should carry.

## Findings

### Blocking

**B1 - PLAN item 2's decode slot share (SCHED-6) is deferred: the weights ship, no consumer exists.**
PLAN-p5-ranks.md:8-10 requires the engine's "admission order and the decode slot share follow rank (SCHED
rules)". Admission order is implemented (serve/qfn_engine.py:2343-2362, 2398-2415; serve/ranks.py:54-69), but
the share is not: `ranks.share_weight` / `ranks.shares` (serve/ranks.py:72-84) are pure policy, pinned by
serve/test_qfn_rank_sched.py:172-209, and a tree-wide grep finds no consumer outside the tests. The place
SCHED-6/DRAFT-2 says the split lives - the draft-width controller, engines/qfn/include/strata/spec/controller.hpp
- carries no rank at all (grep: no "rank" in the file), and the C++ engine ignores the `rank=N` key the driver
now writes (serve/qfn_engine.py:2007-2010; engines/qfn/src/program/generate.cpp:25335 "unknown keys are
skipped"). So no request's decode share follows its rank anywhere in the tree: a rank-9 and a rank-1 request
decode at identical width. The coder disclosed this (REPORT-p5-ranks.md:137-142) as engine-internal, GPU-side
and untestable under the plan's CPU-only clause; the rule does not bend for the reason given. The related
SCHED-8 half - "paused at the next step when any rank >= 1 request arrives" (ref/SPEC-saguaro.md:129) - is
likewise unwired (REPORT-p5-ranks.md:143-145, deviation 3): the admission gate (serve/qfn_engine.py:2345-2352,
serve/ranks.py:97-108) covers "admitted only when idle", a rank-0 request already decoding is never cut. A
narrow race follows from that: a RE-admitted (new=False) rank-0 request gets no post-acquire recheck
(serve/qfn_engine.py:2355 is `new`-only), so a rank >= 1 starting in the gate-to-acquire window can find it
on the lines; the deferred mid-decode pause is what would catch it. Fix direction: wire the share where the
plan requires it (rank transport to the engine + the controller's rank share, buildable here; the card-side
tests go to the manager), or the plan's item 2 must be re-scoped by Ken before merge - not by the coder.

### Nits / observations (non-blocking)

- **N1** The schema's `rank` field (wire/schema.toml:155-158, 180-183, 213-216, 242-245) has no producer: the
  runtime path carries rank only as the text-line k=v key (serve/qfn_engine.py:2007-2010); the binary codec's
  Gen/Geni/Bgen/Bgeni `rank` is never set by any code in the tree (the driver writes text lines; serve.wire is
  used by the handshake and the codec tests). Consistent with the schema's own note, but whoever lands the
  engine RankPolicy will find the structured field always absent - wire it or drop it then.
- **N2** With the feature OFF (SAGUARO_ADMIT_SHORT_FIRST unset -> 0, serve/qfn_engine.py:317-319),
  `_rank_ordering()` is evaluated on every ~0.5 s loop iteration of every new waiter
  (serve/qfn_engine.py:2343): one RLock acquire + wait_lens scan per iteration. Behaviour identical, cost
  negligible; a cached flag per waiter would do it if it ever matters.
- **N3** When rank ordering is active it fully supersedes SAGUARO_ADMIT_SHORT_FIRST
  (serve/qfn_engine.py:2408-2410 returns before the short-first logic): the two orderings do not compose.
  Documented in the docstring; only bites when an explicit non-5 rank is present. Fine as designed, noted.
- **N4** Aging restarts on re-admission (REPORT-p5-ranks.md:146-148, deviation 4, disclosed): a give-way
  request re-queues with a fresh entry (serve/qfn_engine.py:2317), so SCHED-10's "aging bounds the admission
  wait" (ref/SPEC-saguaro.md:132) can be stretched by repeated #656 give-ways. Carried for the manager.
- **N5** serve/test_qfn_rank_sched.py:333-337 (`test_a_rank_5_request_never_reaches_the_idle_gate`) is
  tautological - it asserts `rank != ranks.RANK_MIN` for (None, 5) without exercising any gate. The gate
  itself is covered for real by :248-310; this test adds nothing.
- **N6** serve/ranks.py has no trailing newline at :108 (inherited from 521613a73f, kept through the fix
  commit 2c3b519fe9). Trivial.
- **N7** On a fresh server `_last_rank_end = 0.0` (serve/qfn_engine.py:1379-1382) makes `idle_for_s` the whole
  monotonic clock, so a rank-0 request runs immediately on an idle box - disclosed as intended
  (REPORT-p5-ranks.md:52-54). Noted because "idle since the last rank >= 1 ended" reads oddly against a
  process that has never ended one.

## Checks performed (the brief's list)

- **Correctness**: no bug found beyond B1/N4. `parse_rank` refuses bool/fraction/float/out-of-range, never
  truncates (serve/ranks.py:28-45, pinned serve/test_rank_server.py:26-59); the ceiling chain (key
  `max_rank` > run config `rank_ceiling` > default 5) is right (serve/server.py:4444-4451); `_admit_next`'s
  rank branch can never see an empty wait_lens (only caller is `_take_control`, whose entry is queued for the
  whole wait, serve/qfn_engine.py:2320-2322, 2378-2384); the rank-0 gate's None-waiter hole was caught and
  fixed by the coder's own tests (serve/ranks.py:104-106, commit 2c3b519fe9).
- **Feature OFF byte-identical**: confirmed. Rank key sent only for a non-default int rank
  (serve/qfn_engine.py:2007-2010; rank 5/None/bool send nothing, pinned serve/test_qfn_rank_sched.py:316-325);
  ordering gate off with all-default waiters (serve/qfn_engine.py:2343 + ranks.py:65-69, pinned
  test_qfn_rank_sched.py:81-86, 339-343); rank-0 gate never fires without a rank 0; `_admit_next` falls
  through to the old short-first logic (serve/qfn_engine.py:2411-2415); `_last_rank_end` is bookkeeping nothing
  reads on the OFF path; `req["_rank"]` (default 5) rides sampling but changes no line and no figure - the
  expert counters count every rank-5 request under 5 exactly as before (serve/server.py:8144-8145,
  serve/test_rank_serve.py:64-81). The one visible OFF-path change: a body `"rank"` that was a 400
  ("unsupported Responses parameter") is now accepted (serve/responses.py:106-110) - that is the feature, not
  a behaviour change with the feature unasked. `key_entries` gains `max_rank` (serve/server.py:9418-9438);
  every consumer reads named fields (serve/server.py:10158-10162, 10917-10924), nothing iterates the entry.
- **Locks / threads / stdout**: `slot_cv` is a Condition over an RLock (stdlib default, serve/qfn_engine.py:1367),
  so `_rank_ordering`'s self-acquire (serve/qfn_engine.py:2390-2396) nests safely - the report's claim
  verified. No new locks; no nested acquire of a non-reentrant lock. `_note_rank_cap` prints one flushed line
  under its own once-per-key set (serve/server.py:4507-4520), mirroring the existing `_note_priority_cap`
  (serve/server.py:4496-4505) - the unsynchronized set is the existing pattern (worst case a duplicated cap
  line), not a new risk. The thread tests drive the real `_take_control` gates on threads
  (serve/test_qfn_rank_sched.py:248-310).
- **Generated file**: wire/schema.toml (source) + wire_gen.{py,hpp,cpp} + docs/WIRE.md changed together in
  521613a73f, purely generator-shaped; the hash embedded in all three generated artifacts
  (serve/wire/wire_gen.py:24, runtime/wire/wire_gen.hpp:27, docs/WIRE.md:4) equals the sha256 I computed of
  the new wire/schema.toml (8ffeb6f6...); proto stays 3, the field is additive. `gen.py --check` not run (not
  a plan-named test module); the hash + shape check is the read-only equivalent. serve/qfn_engine.py's
  generator rule verified inapplicable in this tree: tools/saguaro/extract_qfn_engine.py and engines/qfn/serve
  were deleted at ancestor 3b064de7d9 (verified: `git log --diff-filter=D`, path absent), and
  serve/qfn_engine.py:3 declares "This file is the source: edit it directly" - as the four wave-A branches
  recorded. Nothing generated was hand-edited.
- **Tests exercise the change**: yes - server tests drive the real `Service.check_request` (25), engine tests
  drive the real `_take_control`/`_admit_next` on threads + a fake clock (31), the serve test drives
  check_request + Service.run + the expert ledger through a fake engine (1). Re-run here, CPU only, one at a
  time: serve.test_rank_server 25 OK, serve.test_qfn_rank_sched 31 OK, serve.test_rank_serve 1 OK - matching
  the report. No test weakened: all three modules are new, no existing test file touched (name-status
  verified); the one ranks.py change is a strengthening (None waiters now hold the rank-0 one).
- **Paths / secrets**: diff scanned - no path outside the repo, no secret, no attribution lines; commits are
  per numbered step with named-path adds (521613a73f, 1065448cbe, 2c3b519fe9, 2bda07acdf).
- **Report tracking**: the plan says "REPORT-p5-ranks.md untracked"; the coder committed it (the run
  instruction wins; disclosed, REPORT-p5-ranks.md:152-153, the wave-A precedent). Present and accurate.

## Plan conformance

| PLAN-p5-ranks item | Status |
|---|---|
| 1. Server: principal ceiling (config, default 5); lowering-only X-Saguaro-Rank header / `rank` body field, never a raise above the ceiling; effective rank on the wire-3 request frame (schema field, generated codecs) | done (521613a73f): serve/server.py:1399-1409, 4212-4214, 4434-4451, 9418-9438, 10926-10937, 13116-13120; wire/schema.toml:155-245 + the regenerated codecs; serve/responses.py:106-110, 269-273 |
| 2. Engine (QFN): admission order AND the decode slot share follow rank; lowest rank runs only in idle time; per-rank counters count it; feature-neutral when every request is rank 5 (test) | deferred (partial): admission order + rank-0 idle gate + counters + feature-neutrality done (1065448cbe); the decode slot share (SCHED-6) has no consumer anywhere (B1) and the SCHED-8 mid-decode pause is unwired (deviations 2-3) |
| 3. Tests: server unit (ceiling, lowering, refusing raise), engine scheduler unit on a fake clock (order, share, idle-only rank 0, aging), one serve-level test through a fake engine; CPU only | done (2c3b519fe9): serve/test_rank_server.py (25), serve/test_qfn_rank_sched.py (31), serve/test_rank_serve.py (1); re-run here, all OK, CPU only |

No PLAN-UPDATE or RCA is named as binding; none found. The migration's P5 item 4 remainder (engine RankPolicy
beyond admission, heartbeats with queue position, client deadline -> wait_expired, ref/PLAN-migration.md:229-232)
is outside this plan's three items and was not required here; the exit items that ride item 4 (L1 rank tests,
serve suite on saguaro-fake, G4 ranks) are listed by the coder as GPU/manager work.

## GPU tests owed to the manager (none run here - no GPU, no engine, no nvidia-smi)

As listed in REPORT-p5-ranks.md:115-127, confirmed not run in this review: (1) the live engine's skip of the
`rank=N` k=v key on card (both GEN and BGEN paths, text and picture); (2) card-side rank behaviour under real
load (admission order, the rank-0 idle rule, per-rank expert counters on /metrics); (3) the migration's P5
exit items riding item 4 (L1 rank/displacement/grace/lowering tests incl. rank-8-vs-lifted-agents, serve suite
on saguaro-fake, G4 ranks); (4) the handshake engine CUDA+HIP builds owed since P5 item 2. Whatever B1's fix
round lands (engine-side share wiring) adds its own card-side tests to this list.

Rules checked: SCHED-4, SCHED-5, SCHED-6, SCHED-7, SCHED-8, SCHED-10, OBS-3 (ref/SPEC-saguaro.md:125-136,
205; plans/arch-next/SPEC-saguaro.md is absent from this worktree, rule ids cited from ref/SPEC-saguaro.md);
VER-6, R24 - the review contract tools/review_lint.py enforces (lint run on this file).

Review run read-only per the brief: no code edited; REVIEW-RESULT.md the only file written (committed
named-path, the house way); the plan's three test modules run one at a time, CPU only; no GPU, no engine, no
nvidia-smi; no path outside the worktree; no sub-agents; no questions asked; relative paths only; no cd, no
git stash, no git add -A; no attribution lines.