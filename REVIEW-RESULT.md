# REVIEW-RESULT - wait-forever-refusal

VERDICT: MERGE-WITH-NITS

Scope note: the brief's range `84a81a62e8..HEAD` carries this run's four commits - 654ed1549e (step 0, disclosed:
the base move, release/1.3.x v1.3.10 d252157ace merged in), fcb6b02cd6 (step 0, disclosed: the saguaro-fake
stand-in + its test, taken from saguaro/q1-p1-gpu-fake), d07d9fa2c3 (step 3, the fix), 18572c3e34 (the REPORT) -
and, through the merge, the 1.3.10 release lineage (287 files), which is the released base, reviewed at release.
The merge was checked to have brought 1.3.10 in whole: the diff from the release tip to the merge
(d252157ace..654ed1549e) is exactly the branch's own p40 work (8 files), no 1.3.10 content rolled back; the p40
gate rides intact (gemm.cu:1094-1096: 640/768/8192); the CHANGELOG conflict kept both sides (the 1.3.11
(unreleased) heading above the 1.3.10 (2026-12-16) section) and VERSION stays 1.3.11-dev, which satisfies
serve/test_update.py:112-119's heading pin (re-derived by hand: "1.3.11-dev".split("-")[0] == "1.3.11" == the
top heading). Read-only: this file is the only thing written; nothing else edited, nothing else committed.

## Plan conformance

| item | what the PLAN requires | state |
|---|---|---|
| 1 | Where a BGEN refusal leads to a retry/wait in v1.3.10 (serve/server.py + serve/qfn_engine.py); is there any bound (time, attempts, or "need > the most the engine can ever give")? Name file:line. | done (REPORT step 1, 18572c3e34) - the report maps the unbounded loop with the merged tree's line numbers: the BADM parse serve/qfn_engine.py:2085-2088, the two wait entry points :2594-2600 (queued admission) and :2624-2634 (admission read), `_leave_slot` :2816-2883 (before snapshot, cancel guard, ContextTooLong, the elder, item C's NO_ROOM_WAIT_S wait), the retry loop :2638-2642 - and shows no bound applies: BGEN_REFUSALS_MAX (:2251) bounds the other refusal, ContextTooLong bounds only context length, the elder queues, the queue deadline is cleared before the wait. I spot-checked the cited lines against the merged tree (at fcb6b02cd6 both serve/qfn_engine.py and generate.cpp are byte-identical to release/1.3.x - `git diff d252157ace fcb6b02cd6` over both empty) and the generate.cpp cites (:18473, :18521-18534, :18630-18636, :21706, :25565, :25589, :29534) all carry what the report says. Answer verified: no bound. |
| 2 | Can the real engine (engines/qfn generate.cpp batch admission) return such a refusal for a request within --max-context that can never be satisfied (need > total VRAM+pinned room)? If yes: the request must get a clear error (like "context too long", with the numbers) instead of waiting, and a heartbeat/log line meanwhile. | done (REPORT step 2 analysis; the fix in d07d9fa2c3) - the report answers YES: slot_admit_fit (generate.cpp:18458-18546) gives the expert cache to 0, drops the idle slots, reclaims the RAM tier and takes fresh room, and past that refuses with "no RAM / no VRAM / slot budget" (:18521-18534) with nothing running to change the outcome; the load-time context guarantee (CTX-3, :7662-7701) proves the RAM-side fit, not the VRAM window; and the solo path's own terminal answer for the same window is an ERR with the numbers (:25565, :25589) - the engine itself treats "the card gave all it can" as terminal. The fix implements the plan's demand driver-side (the waiting is the driver's, and ContextTooLong - the plan's model - is itself driver-side): past two idle refusals the request ends with EngineOutOfVram / EngineOutOfRam carrying the numbers (serve/qfn_engine.py:2865-2880), and the wait's log line carries the count against the bound (:2884-2888); the heartbeats are unchanged. Disclosed design point: the driver cannot tell a hopeless BADM 0 solo from item C's legitimate wait on the first refusal, so the error lands on the third idle refusal (~4.5 s), not instantly - the plan's "instead of waiting" is met in substance (it ends with the error within seconds, never for ever); the margin is REPORT open question 1, left to the manager. |
| 3 | Fix with a test (the fake engine case above must end with that error within seconds), and make serve/test_saguaro_fake.py's case assert the new behaviour. Base: release/1.3.x (v1.3.10). | done (d07d9fa2c3; the base merged at 654ed1549e) - serve/test_saguaro_fake.py:122-141 (the plan's case, renamed from ..._refuses_it): the 1 MiB card's hopeless 128-token prompt ends with EngineOutOfVram asserted < 30 s, the message carrying 128 / 262,144 / "waiting for a slot cannot answer it", the engine's own `free=1048576 need=1966080` in its log, and the engine going on for a prompt the card CAN hold. I re-ran the plan's module here, CPU-only, one at a time: `TMPDIR=scratch ... -m unittest serve.test_saguaro_fake -v` -> 5 OK in 9.9 s (scratch/review/test-saguaro-fake.txt); the formerly-hanging case ends in ~4.5 s (two NO_ROOM_WAIT_S waits, the error on the third refusal). The one-refusal case (:111-120) asserts item C's course is kept - answered on the retry. |
| 4 | "REPORT-wait-forever-refusal.md maps 1-3, 'Rules checked'. No GPU." | done (18572c3e34) - the REPORT maps steps 0-3 plus the tests run, the GPU list and the open questions, and carries a Rules checked section; no GPU verified: the fix is driver Python against the Python stand-in (models/fake/saguaro_fake.py) under the real driver, and every path I exercised touches no CUDA/HIP binary, no engine, no nvidia-smi. |

The plan names no PLAN-UPDATE; it cites RCA item C (paul-kv-giveway-164k-2) as the behaviour to preserve -
preservation verified: one idle refusal is still waited out and answered (serve/test_saguaro_fake.py:111-120; the
house NO_ROOM fake shape refuses exactly twice per conversation, serve/test_batch_admit_fallback.py:307, and the
bound counts past two, serve/qfn_engine.py:2803/:2871). No required item is absent or postponed by the coder.

Test-change check (the brief's FIX-FIRST trigger - "a test changed from 'answered' to 'refused/fails', or any
weakened assertion"): the two renamed tests move refused->answered and refused->refused-with-numbers, not the
other way round. The old ..._fails_honestly assertion (one ADMIT_FAIL refusal ends with EngineOutOfVram) could not
hold on the merged 1.3.10 base - the base answers on retry (item C) - and int-14a's own integration fix
(730692ce6f, in this repo's history) made the same adaptation to the same base semantics. The new test is
stronger, not weaker: answer equality + the refusal pinned in the engine's log + the next request answered. The
hopeless case keeps assertRaises and adds the timing bound, the message numbers, the engine's own figures and
engine-continuation. No weakening found.

## Findings

No correctness bug; no HIGH, no MEDIUM, no LOW. Three NITs and four INFOs:

- NIT-1 REPORT-wait-forever-refusal.md:4 - "319 identical retries in ref/fake-requests.log": the worktree's
  ref/fake-requests.log carries 329 identical lines (wc -l = 329; sort -u = 1 line). The report repeats the
  plan's count without recounting the file. The substance (hundreds of identical retries, the hang) stands; the
  number should be the file's.
- NIT-2 serve/qfn_engine.py:2884-2888 - the wait log line prints "room refusals with nothing running: 0/3 - the
  last ends the request with the numbers" even when room_idle is None - i.e. for a caller that passes no bound
  (the direct _leave_slot callers at serve/test_batch_admit_fallback.py:220/:267 pass none, so the bound does not
  apply to them). The line then promises an end that cannot come on that path. Test-only reachability; the
  wording would read true keyed on `room_idle is not None`.
- NIT-3 REPORT-wait-forever-refusal.md:200-201 - "the server's existing 400 path": EngineOutOfVram
  (serve/qfn_engine.py:350-354) is a ValueError with no `code` attribute and its own docstring says "a 503
  otherwise"; the server's nonfinite retry-when-nothing-produced (serve/server.py:8165-8169) does not fire on the
  new message (it lacks "non-finite"), so a hopeless request ends with the error at once - good - but the HTTP
  shape is the generic ValueError path's, not a pinned 400. REPORT open question 3 already hands the error-code
  decision to the manager; the phrasing overstates what exists.
- INFO-1 serve/qfn_engine.py edited directly - the standing instruction names engines/qfn/serve/server.py +
  tools/saguaro/extract_qfn_engine.py; both are absent from HEAD, from release/1.3.x (d252157ace) and from the
  base 84a81a62e8 (git ls-tree verified), deleted by 3b064de7d9 ("QFN: serve/qfn_engine.py is the source; delete
  Strata's dead server"), an ancestor of the release tip. REPORT:223-227 discloses this. Direct edit is the only
  available route on this tree; the instruction's premise is stale, not skipped.
- INFO-2 models/fake/__init__.py:39 - FakeSpec.resident_base (64 MiB) is declared but never read (grep: the
  declaration is the only hit); the stand-in's FakeCard accounts from zero. The file came byte-identical from
  saguaro/q1-p1-gpu-fake (verified: `git diff 997461a586 fcb6b02cd6` over models/ + serve/test_saguaro_fake.py +
  .gitignore is empty - what int-14a merged), so it is carried, not introduced; the tests' arithmetic
  (free=1048576 need=1966080) is consistent without it.
- INFO-3 serve/test_paul_kv_rc3.py:1 - the docstring's absolute "a conversation within --max-context is never
  refused for memory" is now qualified by the bound (three idle refusals end the request with the error - the
  plan's demand). Historical wording of the rc3 fix; the module's assertions stay compatible: its fake never
  sends a BADM 0 refusal (only ERR lines at :99/:109, or direct answers), so the bound path is never exercised.
- INFO-4 The range's 1.3.10 lineage (the merge's 287 files) is the released base, reviewed at release; this run
  re-touches none of it - serve/qfn_engine.py and generate.cpp are byte-identical to release/1.3.x at fcb6b02cd6
  (`git diff d252157ace fcb6b02cd6` over both empty), and the fix rides only on serve/qfn_engine.py.

## Verified clean per the brief

- Correctness: room_idle is a per-request [count] list (serve/qfn_engine.py:2424), mutated only by that
  request's thread - the increment runs outside any lock (:2865-2870), the reset under slot_cv with no nested
  acquire of a non-reentrant lock (:2901-2905; a plain list assignment). The fatal raise lands after the slot is
  freed (slot_live/slot_busy, :2851-2856) and before `no_room += 1`, so no counter imbalance, and
  generate_batched's finally (:2713, with _room_elder_leave at :2737) still runs - an elder set earlier
  (time-based) cannot be left stale behind the ended request. why is in {"ram", "solo"} at both call sites
  (:2601, :2636), matching the exception mapping (:2872: ram -> EngineOutOfRam, else EngineOutOfVram). ctx is
  defined before the new block (:2859, getattr with default 0) and the message degrades cleanly at ctx = 0
  (:2877's `if ctx`). The bound is exactly three idle refusals (raise at count > ROOM_IDLE_REFUSALS_MAX = 2,
  :2803/:2871): item C's single-refusal course and the house's NO_ROOM fake shape (refuse twice, answer the
  third - serve/test_batch_admit_fallback.py:307) both survive; a running request ending resets the count (the
  wait making progress), and the reset fires only on the non-idle path, so the idle count cannot be reset away
  mid-sequence.
- Feature OFF: there is no switch - the bound is unconditional (the plan's fix). Below the bound, and on the
  busy-slot path, behaviour is unchanged except the wait log line's text; the pins on that text hold (I evaluated
  serve/test_batch_admit_fallback.py:223-240's own expressions against the file: all 7 pass - the forbidden
  strings absent, raise_bad_finish count 1, the cancel guard, `raise ContextTooLong`, "waits for the engine's own
  give" and `if finish == "vram":` all present).
- Locks / threads / stdout: no new lock, no new thread; the changed print is a single flush=True call (one line,
  nothing to interleave); the stand-in's protocol writer holds its own lock (models/fake/saguaro_fake.py:95,
  :98-101).
- Generated file: see INFO-1 - serve/qfn_engine.py is the source on this tree (the generator pair was deleted by
  3b064de7d9); there is no generator to run, and the diff's serve/qfn_engine.py change is exactly the fix.
- Tests that really exercise the change: serve/test_saguaro_fake.py re-run here (5 OK, 9.9 s, CPU-only): the
  plan's case ends with the error in ~4.5 s, the message carries the numbers, the engine's figures are in its
  log, and the engine goes on; the one-refusal case is answered on the retry. The adjacent modules were
  hand-checked (not run - the plan names only serve.test_saguaro_fake): test_batch_admit_fallback (source pins
  pass; its fakes refuse at most once per request, --fail-once, or twice per conversation, NO_ROOM),
  test_room_wait_bound (the ELDER fake refuses only the first 1.0 s and hold_a_slot(eng, 2, 2.0) at :257 covers
  the elder's whole refusal window, so `before` is never empty and no idle refusal counts; GIVE_ROOM refuses
  once; NO_ROOM twice; the cancel and TooLarge paths untouched), test_paul_kv_giveway (refuses only tries == 1,
  :91), test_paul_kv_rc3 (no BADM 0 refusals - INFO-3), test_lone_in_main (only BADM slot 1, a success marker;
  the no_room bookkeeping is balanced), test_vram_refusal / test_qfn_vram_finish (no _leave_slot or log-text
  pins), test_server's "no room to answer" 400 (the server's own budget check, a different path - the coder
  read it).
- No paths outside the repo, no secrets: the run's diffs scan clean (no /data, /tmp, keys or tokens); the REPORT
  names only the sanctioned interpreter path and the in-worktree ref/.
- House: named-path commits (d07d9fa2c3 = CHANGELOG.md + serve/qfn_engine.py + serve/test_saguaro_fake.py;
  fcb6b02cd6 = .gitignore + models/* + serve/test_saguaro_fake.py; 18572c3e34 = the REPORT alone); no git
  add -A; no attribution trailers on the run's commits (the range's single grep hit, 37ffc3fe1f, is a
  merged-lineage review commit whose message states it carries none); the tree is clean; the REPORT is tracked
  (force-added past the shared info/exclude, the house way), PLAN-wait-forever-refusal.md stays untracked per
  the shared exclude, and scratch/ stays out (my run's files: scratch/review/).
- Pre-fix evidence: the report's reproduction files are present and consistent - scratch/wfr/repro-prefix.log
  carries 23 "could not hold this conversation" lines (the report's "23 identical cycles in 45 s"),
  scratch/wfr/repro-requests.log the identical BGEN refusals, and ref/fake-requests.log the int-14a log (NIT-1's
  329 lines). I did not re-run the pre-fix hang (it needs the base tree; the evidence above is what the report
  claims).

## GPU list for the manager

None owed for this fix - it is driver Python, CPU-tested against the stand-in under the real driver; the REPORT
lists no owed card item either. The report's two optional card items stand as written (REPORT:181-186): (1) the
real engine's hopeless shape on a card - confirm the engine refuses BADM 0 solo with its stderr numbers, the
request ends with the driver's error within seconds, and a legitimate item-C wait is still answered (the
ROOM_IDLE_REFUSALS_MAX margin, open question 1); (2) the BADM-numbers follow-up's card A/B if taken (open
question 2). This review adds nothing to the list.

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md does not exist in this repo or its history - verified
across all branches; this run's commits change driver Python, a CPU stand-in, tests and the CHANGELOG, no engine
C++; the room-wait behaviour the bound touches is governed on other branches by spec-trace's CTX-1/CTX-2 -
spec.lock, not in this tree - and both were verified compatible by hand above).