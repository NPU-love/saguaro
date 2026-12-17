VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT.md - p5-ranks local agent review, round 2 (read-only; REVIEW-RESULT.md the only file written)

This is the second review of `git diff ad5fbaaaa5..HEAD`. Round 1 (commit 76bdff5301) returned FIX-FIRST on one
blocking finding, **B1**: PLAN item 2's decode slot share (SCHED-6) had no consumer - `ranks.share_weight`/`shares`
shipped pure and tested, the C++ draft-width controller carried no rank, and the engine skipped the `rank=N` key the
driver wrote, so no request's decode share followed its rank; the related SCHED-8 mid-decode pause was unwired and a
re-admitted (new=False) rank-0 request got no post-acquire recheck. The coder's fix round (853147f3c9, c2451fa13c,
82117225e7, 482978d901, fc21043ce6 + FIX-REPORT.md afe6fa3a78) addresses B1 and two cheap nits (N5, N6). I reviewed
the whole diff against PLAN-p5-ranks.md, REPORT-p5-ranks.md and FIX-REPORT.md.

**The fix round resolves B1.** The decode share now has a consumer end to end, SCHED-8's mid-decode half is wired, and
the gate-to-acquire race is closed. All three plan items are done. I found no correctness bug in the fix round and no
weakened test. The verdict is MERGE-WITH-NITS: the remaining items are disclosed observations and carried nits, none
blocking. One disclosed gap (SCHED-6's prompt-read-slices clause) is flagged first for the manager's scope call.

## Findings

### Blocking

None. B1 (round 1's only blocking finding) is fixed and verified - see "B1 resolution" below.

### Disclosed gap - flagged for the manager's scope call (not blocking on my reading)

**O1 - SCHED-6's second clause ("prompt-read slices go to the higher rank first", ref/SPEC-saguaro.md:127) is not
wired.** Disclosed by the coder (FIX-REPORT.md:115-118). What ships is SCHED-6's first clause - the decode share:
`split_by_rank` (engines/qfn/src/spec/controller.cpp:57-99) splits the leftover draft rows by w(r) = 2^((r-5)/2),
consumed by the decode windows' `plan()` (engines/qfn/include/strata/program/window_plan.hpp:157-174). The prompt-read
loop keeps its member order (window_plan.hpp:128-131, 152-156), stable under equal ranks, so feature-OFF is unaffected
either way. My reading: PLAN item 2 requires "the **decode** slot share follow rank" (PLAN-p5-ranks.md:8) - the decode
side - and prompt reads are a separate resource governed by SCHED-12 (ref/SPEC-saguaro.md:135, "prompt reads run beside
decoding on their own streams"); SCHED-6's own text separates the two clauses with a semicolon. Round 1's B1 was framed
as "no request's **decode** share follows its rank" (REVIEW-RESULT.md:18-36) and did not mention prompt reads, so the
fix round met the bar that was set. **If the manager reads item 2's "(SCHED rules)" as requiring all of SCHED-6, this
becomes FIX-FIRST**; I flag it here so it is not passed over silently. On the plan's wording and the round-1 precedent I
do not treat it as blocking.

### Nits / observations (non-blocking)

- **N1 (carried)** The schema's `rank` field (wire/schema.toml:155-158, 180-183, 213-216, 242-245) has no binary-codec
  producer: the runtime carries rank only as the text-line k=v key (serve/qfn_engine.py:2007-2010), which the engine now
  reads (engines/qfn/src/program/generate.cpp:25341-25345, 20772-20776). PLAN item 1 required the schema field + generated
  codecs (done); the binary producer comes with the binary request path. FIX-REPORT.md:67-73. Carried.
- **N2 (carried)** With the feature OFF, `_rank_ordering()` is evaluated on every ~0.5 s loop iteration (serve/qfn_engine.py:2343):
  one RLock acquire + wait_lens scan. Behaviour identical, cost negligible (round 1's own finding). Carried.
- **N3 (carried)** When rank ordering is active it fully supersedes SAGUARO_ADMIT_SHORT_FIRST (serve/qfn_engine.py:2343, 2423-2425):
  the two orderings do not compose. Documented; only bites when an explicit non-5 rank is present. Carried.
- **N4 (carried for the manager)** Aging restarts on re-admission: a give-way request re-queues with a fresh entry
  (serve/qfn_engine.py:2317, 2488), so SCHED-10's "aging bounds the admission wait" (ref/SPEC-saguaro.md:132) can be
  stretched by repeated #656 give-ways. A policy question, not a defect this round was asked to fix. FIX-REPORT.md:85-88.
- **N7 (carried)** On a fresh server `_last_rank_end = 0.0` (serve/qfn_engine.py:1382) makes `idle_for_s` the whole
  monotonic clock, so a rank-0 request runs immediately on an idle box. Disclosed as intended (REPORT-p5-ranks.md:52-54).
- **N5 / N6 (fixed this round)** N5: the tautological idle-gate test was replaced by one that runs the real `_take_control`
  gate (serve/test_qfn_rank_sched.py:381-409) - a strengthening, not a weakening. N6: serve/ranks.py gained its trailing
  newline (serve/ranks.py:108). Both verified.

## B1 resolution (round 1's blocking finding) - verified

1. **The controller's rank share (SCHED-6).** `rank_share_weight` (engines/qfn/include/strata/spec/controller.hpp:38-41)
   is w(r) = 2^((r-5)/2) by BASE rank (out of range reads as the default 5), the compiled copy of serve/ranks.py:72-75.
   `split_by_rank` (engines/qfn/src/spec/controller.cpp:57-99) splits the leftover draft rows by those weights, capped at
   each member's want. Its shape matters for the neutrality clause: while every eligible member carries the SAME weight
   (every request at one rank) it runs the one-per-member-in-turn round-robin verbatim (controller.cpp:70-78) - byte-identical
   to the old loop by construction, not by argument; under differing ranks it is smooth weighted round-robin (controller.cpp:81-98).
2. **The windows consume it.** `window_plan::Slot` gains `rank` (window_plan.hpp:75-76, default 5) and `plan()` splits the
   leftover rows through `split_by_rank` (window_plan.hpp:157-174). The equal-rank case is the old round-robin (pinned by the
   pre-existing "rows short: drafts shared out in turn" test and a new all-rank-5 pin).
3. **SCHED-8's mid-decode half.** A rank-0 member's DECODE is paused at a window where a rank >= 1 member decodes beside it
   (window_plan.hpp:112-114, 121-126); its prompt read is never paused (admission already gated it). It takes its rows back
   on an idle window.
4. **The rank transport.** The engine now READS the `rank=N` key the driver writes instead of skipping it: `req_rank` in the
   GEN/GENI key loop (generate.cpp:25301, 25341-25345), `AdmReq.rank` in `adm_parse` for BGEN/BGENI (generate.cpp:20744-20745,
   20772-20776), `BSlot.rank` (generate.cpp:16667) set at every seat a slot goes active from (generate.cpp:21598, 22649, 29281),
   and `plan_slot` hands it to `window_plan::Slot` (generate.cpp:16872). A value outside 0-9 reads as the default. Feature-neutral:
   the driver sends no rank key for rank 5 / None (serve/qfn_engine.py:2007-2010), so every slot keeps the default.
5. **The narrow race.** `_take_control`'s rank-0 idle gate is now re-checked AFTER the acquire for the first admission AND the
   re-admission alike (serve/qfn_engine.py:2363-2377) - not conditioned on `new`, closing the round-1 race where a RE-admitted
   (new=False) rank-0 request got no post-acquire recheck. The gate is held-never-refused (release + notify + continue).

I re-ran the tests that pin B1 myself (CPU only): `controller_test` (g++ -std=c++17, built from controller_test.cpp +
controller.cpp) prints "controller tests: OK"; `window_plan_test` (g++, the strata_spec sources) prints "window_plan_test:
all passed" - the pre-existing pins included. I also read `split_by_rank` and `plan()` against the old round-robin: the
all-same-weight path is the old loop row for row (same eligible set, same ascending order, same cap), so the feature-OFF
path is byte-identical by construction.

## Checks performed (the brief's list)

- **Correctness**: no bug found. `parse_rank` refuses bool/fraction/float/out-of-range, never truncates (serve/ranks.py:28-45);
  the ceiling chain is right - the key's `max_rank` (serve/server.py:4444), else the run config's `rank_ceiling`
  (serve/server.py:4446), else 5 - with a higher ask clamped and logged once per key (serve/server.py:4448-4451, 4506-4520);
  `effective_rank` ages +1/60 s capped at base+3 and 9, rank 0 never, None at the default (serve/ranks.py:54-62);
  `split_by_rank` terminates (each iteration decrements budget or breaks) and never overfills past a want
  (engines/qfn/src/spec/controller.cpp:81-98); the rank-0 recheck excludes the request's own entry and reads `slot_busy`
  before it takes a slot (serve/qfn_engine.py:2369-2372).
- **Feature OFF byte-identical**: confirmed. No rank key for rank 5 / None / bool (serve/qfn_engine.py:2007-2010); the
  ordering gate is off with all-default waiters (serve/qfn_engine.py:2343 + serve/ranks.py:65-69); the rank-0 gate never fires
  without a rank 0; on the C++ side every slot keeps rank 5 (no key sent), `split_by_rank` runs its round-robin path verbatim
  and the pause never triggers (window_plan.hpp:123 needs `s.rank == 0`). Pinned by window_plan_test's all-rank-5 row and
  controller_test's equal-rank pins, both of which I ran.
- **Locks / threads / stdout**: `slot_cv` is a Condition over an RLock (stdlib default), so the new post-acquire recheck's
  self-acquire (serve/qfn_engine.py:2369) and `_rank_ordering`'s (serve/qfn_engine.py:2410) nest safely - no nested acquire of
  a non-reentrant lock; no new locks. The race test drives the real `_take_control` on a thread with a Racing ctl proxy
  (serve/test_qfn_rank_sched.py:312-356). `_note_rank_cap` prints one flushed line under its own once-per-key set
  (serve/server.py:4506-4520), mirroring the existing `_note_priority_cap` - the existing pattern, not a new risk. The fix
  round adds no new print lines.
- **Generated file**: `serve/qfn_engine.py` is edited directly, which the run instruction forbids - but the generator route
  (`engines/qfn/serve/server.py` + `tools/saguaro/extract_qfn_engine.py`) does not exist in this tree: both were deleted at
  ancestor 3b064de7d9 (verified: `git log --diff-filter=D`, paths absent) and serve/qfn_engine.py:3 declares "This file is the
  source: edit it directly", as the four wave-A branches recorded. The rule's intent (no hand-editing a GENERATED file) is
  honoured; the deviation is the route's absence, disclosed (FIX-REPORT.md:110-114). The wire files (wire_gen.{py,hpp,cpp},
  docs/WIRE.md) are generator-shaped and consistent: the sha256 of wire/schema.toml (8ffeb6f6...) equals the hash embedded in
  all three generated artifacts + WIRE.md (recomputed here), proto stays 3, the `rank` field is additive. The fix round touched
  no wire file. `generate.cpp` is likewise edited directly (its own header declares it the driver source); no generator route
  exists for it either.
- **Tests exercise the change**: yes. The fix round's C++ tests call the real `split_by_rank` / `plan()` with differing ranks
  and the real rank-0 pause; the Python race test drives the real `_take_control` post-acquire gate for new=True/False; the
  serve test drives check_request + Service.run + the expert ledger through a fake engine. Re-run here, CPU only, one at a
  time: serve.test_rank_server 25 OK, serve.test_qfn_rank_sched 32 OK, serve.test_rank_serve 1 OK - matching FIX-REPORT.
- **No test weakened**: no existing test removed or loosened. The one replacement (N5) is stronger than the tautology it
  replaces. controller_test and window_plan_test's pre-existing pins all pass (I ran both). The three Python modules are new;
  no existing test file was touched.
- **Paths / secrets**: diff scanned - no path outside the repo, no secret, no attribution lines (verified: no Co-Authored-By /
  Claude-Session / Assisted-by in any commit message; all commits authored by Ken Sanislo). The only absolute paths in added
  lines are the sanctioned /opt/llm/saguaro/.venv/bin/python interpreter in report prose.
- **Commits**: per numbered step with named-path adds (the fix round: 853147f3c9, c2451fa13c, 82117225e7, 482978d901,
  fc21043ce6, afe6fa3a78); never `git add -A`.

## Plan conformance

| PLAN-p5-ranks item | Status |
|---|---|
| 1. Server: principal ceiling (config, default 5); lowering-only X-Saguaro-Rank header / `rank` body field, never a raise above the ceiling; effective rank on the wire-3 request frame (schema field, generated codecs) | done (521613a73f): serve/ranks.py:28-51; serve/server.py:1399-1409, 4212-4216, 4434-4451, 4506-4520, 9401-9438, 10926-10937, 13116; wire/schema.toml:149-245 + the regenerated codecs (hash verified); serve/responses.py |
| 2. Engine (QFN): admission order AND the decode slot share follow rank; lowest rank runs only in idle time; per-rank counters count it; feature-neutral when every request is rank 5 (test) | done: admission order + rank-0 idle gate (1065448cbe); the decode slot share now wired end to end - controller `split_by_rank` (853147f3c9), window_plan consumption + SCHED-8 mid-decode pause (c2451fa13c), rank transport through generate.cpp (82117225e7), post-acquire rank-0 recheck (482978d901); per-rank counters via RequestStat.rank (serve/server.py:8144-8145); feature-neutral pinned by controller_test / window_plan_test / test_qfn_rank_sched. SCHED-6's prompt-read-slices clause is disclosed as not wired (O1 above) |
| 3. Tests: server unit (ceiling, lowering, refusing raise), engine scheduler unit on a fake clock (order, share, idle-only rank 0, aging), one serve-level test through a fake engine; CPU only | done (2c3b519fe9 + the fix round): serve/test_rank_server.py (25), serve/test_qfn_rank_sched.py (32), serve/test_rank_serve.py (1), plus controller_test.cpp / window_plan_test.cpp; re-run here, all OK, CPU only |

No PLAN-UPDATE or RCA is named as binding for this plan; none found. The migration's P5 item 4 remainder (heartbeats with
queue position, the client deadline -> wait_expired, ref/PLAN-migration.md:229-232) and the exit items that ride item 4
(L1 rank/displacement/grace/lowering tests incl. rank-8-vs-lifted-agents, the serve suite on saguaro-fake, G4 ranks) are
outside this plan's three items; the coder lists them as GPU/manager work.

## GPU tests owed to the manager (none run here - no GPU, no engine, no nvidia-smi)

As listed in FIX-REPORT.md:154-165, confirmed not run in this review: (1) the live engine's reading of the `rank=N` key on
card (both GEN and BGEN paths, text and picture) - the slot carries the rank, the windows' plan sees it; (2) card-side rank
behaviour under real load (admission order, the rank-0 idle rule, the SCHED-6 decode share under contention, the SCHED-8
mid-decode pause and its interaction with the takeover/landing and BYIELD paths, the per-rank expert counters on /metrics);
(3) the migration's P5 exit items riding item 4 (L1 rank tests, the serve suite on saguaro-fake, G4 ranks); (4) the handshake
engine CUDA+HIP builds owed since P5 item 2, and a full CUDA/HIP build of the engine with steps 1-3's C++ changes (the C++
was syntax-checked / unit-tested on CPU here, never compiled against the real GPU toolchain). Note: I did NOT recompile the
full generate.cpp translation unit (its GPU-toolchain headers live outside this worktree); I verified the two testable C++
units (controller, window_plan) by building and running them, and read the generate.cpp changes for type/scope correctness
(the `rank` field is an int defaulting to kRankDefault, declared before use in every parse/assign site).

Rules checked: SCHED-4, SCHED-5, SCHED-6, SCHED-7, SCHED-8, SCHED-10, SCHED-12, DRAFT-2, OBS-3 (ref/SPEC-saguaro.md:125-136,
143, 205; plans/arch-next/SPEC-saguaro.md is absent from this worktree, rule ids cited from ref/SPEC-saguaro.md); VER-6, R24 -
the review contract tools/review_lint.py enforces (lint run on this file).

Review run read-only per the brief: no code edited; REVIEW-RESULT.md the only file written (committed named-path, the house
way); the plan's three test modules run one at a time, CPU only, plus the two C++ units I built myself; no GPU, no engine, no
nvidia-smi; no path outside the worktree (temp test binaries under scratch/, gitignored); no sub-agents; no questions asked;
relative paths only; no cd, no git stash, no git add -A; no attribution lines.