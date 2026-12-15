# REVIEW-RESULT.md - re-review of card-runner-fixes2 (46cd633e..HEAD) against PLAN/REPORT-card-runner-fixes2.md (+ FIX-REPORT.md)

VERDICT: MERGE - the range's one FIX-FIRST blocker (the prior review's MEDIUM-1, a report defect) is corrected and
verified live; the three LOW nits are fixed with pins; no new finding of any severity stands against the code.
The delivered code is sound and the report now describes it truthfully. No change is required before merge.

Reviewed: `git diff 46cd633e5928e82fa7eb8a025bfb82f61d97092b..HEAD` - 11 commits: the five under review (the p40
rows kept, bugs 1/2/3, the report), the prior review's REVIEW-RESULT (b28ffca775, verdict FIX-FIRST), the four
fix commits (055977e916 report/MEDIUM-1, 51b9ba83d2 LOW-1, f8adfc2daa LOW-2, 2193a2c450 LOW-3) and FIX-REPORT.md
(cd6575be48). Files: bench/card-1310/{ports,arms,run_batch,table,test_card1310}.py + the three reports.
Everything below was checked by running the code (CPU-only, no GPU anything); the verification output is under
scratch/rereview/ (diffs, the live p40 schedules, test-run.txt) and scratch/check-schedule-identity.py was
re-run at this HEAD.

## The prior review's findings - resolution status

### MEDIUM-1 (was FIX-FIRST) - the report's open question 1 misdescribed the p40 companion collision - FIXED, verified

Commit 055977e916 (REPORT-card-runner-fixes2.md only - the prior review's verdict: the code is not at fault, the
row is kept byte-for-byte as the plan ordered, companions() is pre-existing and unchanged).

* The corrected open question 1 (REPORT-card-runner-fixes2.md:179-195) now states the true mechanism, and I
  re-verified every claim live: companions() (bench/card-1310/ports.py:361-367) reads a companion as a
  HOST-KEYED block (`(p.get("companion") or {}).get(host)`), so sm61-expert-grp's FLAT companion
  (ports.py:165) is silently dropped, never enters base_env, and there is nothing for the switch loop
  (ports.py:443-445) to write over; `--except sm61-table` leaves SAGUARO_SM61_DEFAULTS UNSET
  (live: baseline {SM61_EXPERT_GRP=0} / on/sm61-expert-grp {SM61_EXPERT_GRP=1}, scratch/rereview/p40-sched.txt),
  so "the companion stands" is false either way; with BOTH rows in scope the switch loop writes sm61-table's
  off=0 over any host-keyed companion, so --except sm61-table (or a table change) is owed regardless. The
  manager's shape decision (host-key the row, or teach companions() the flat block) and the regression pin owed
  once decided are recorded (REPORT:190-195, FIX-REPORT.md:24-26) - the right call: changing the row's shape
  unasked would pre-empt the manager's decision and alter the schedule the overnight A/B depends on.
* The p40 dump line is complete and matches live output exactly (REPORT:156-157 vs the live planner,
  scratch/rereview/p40-sched.txt): baseline {SM61_DEFAULTS=0, SM61_EXPERT_GRP=0}, on/sm61-table
  {SM61_DEFAULTS=1, SM61_EXPERT_GRP=0}, on/sm61-expert-grp {SM61_DEFAULTS=0, SM61_EXPERT_GRP=1}.
* The p40 rows are still byte-for-byte the manager's: the two sm61 rows diff identical against
  ref/card-1310-current/ports.py, and ref/card-1310-current/ports.py.orig-p40 is byte-identical to the pre-rows
  bench file (cmp against `git show 46cd633e:bench/card-1310/ports.py` - clean), so the rows are the only delta.

### LOW-1 - reused_check passed vacuously on an empty/unparseable slice - FIXED

Commit 51b9ba83d2: arms.reused_note (bench/card-1310/arms.py:402-412) - when a rep SENT requests
(`sent=bool(arm_recs)`, run_batch.py:752) and its engine-log slice parsed ZERO lines, the record's notes carry
"the engine log's '0 reused' line was not found - the assertion checked nothing", so the plan's '0 reused'
assertion can no longer degrade to a silent no-op when a release rewords the line (the module docstring's own
warning). The note is a note, not a fail - the nonce (the real fix) is on the prompts either way and
reused_per_rep carries the raw counts; a defensible choice, documented in reused_note's docstring. Wired at
run_batch.py:752-754 before reused_check raises (run_batch.py:755-758); pinned by
test_reused_note_says_when_the_assertion_checked_nothing (test_card1310.py:759-766: the vacuous
reused_check(0, []) == "", the note's words, and the two silent cases - lines parsed, nothing sent).

### LOW-2 - the folded decode arm's summed wall was checked against a one-request budget - FIXED (note quality)

Commit f8adfc2daa: run_load's OVER BUDGET label for an arm carrying decode_samples now reads
"arm decode512 of load <load> (the SUM of N answers, not one request's wall)" (run_batch.py:744-747), so the
note can no longer be read as a clocks/box breach when every individual answer stayed inside budget; the
load's own --max-min check is untouched. fold_decode's decode_samples - what the label reads - is pinned by
FoldDecodeTest (test_card1310.py:619-647); the label itself lives in the card-only wiring (prior INFO-1).

### LOW-3 - --decode-reps accepted 0 / negative values - FIXED

Commit 2193a2c450: main() rejects `--decode-reps < 1` with a SystemExit right after parsing
(run_batch.py:1007-1010), closing both halves of the prior finding (0 sent ONE answer - run_arms' gate is
`decode_reps > 1`, arms.py:367 - while estimate() multiplied by 0; a negative made the arm term negative).
Pinned by test_decode_reps_below_one_is_rejected (test_card1310.py:308-312: 0 and -1 both raise SystemExit
through rb.main's --dry-run path).

### INFO-1 / INFO-2 - recorded as no-change, correctly

FIX-REPORT.md:73-85 records both as informational, matching the prior review's own disposition: INFO-1 (the
per-rep mark/slice/assert wiring and the repeated-answer loop are exercised only on-card) matches the plan's
test clause ("unit tests for the planner (no card)") and the card witnesses are listed for the manager below;
INFO-2 (row_switches, ports.py:442, is the whole table's switch set) is consistent with the plan's rule and
affects no current row. No change was the right answer to either.

## New findings

None. Two observations, neither a defect:

* INFO (wording): _interleaved (ports.py:524-544) puts a baseline BEFORE each on-load; the last on-load
  (pon/) has no baseline after it, so "bracketed" is really "preceded". The pairing that matters -
  baseline_for (run_batch.py:932-946) takes the load right before an on-load when it is a baseline - is
  consistent with the placement, and InterleaveTest pins "an on-load's predecessor is a baseline"
  (test_card1310.py:654-668). No action.
* INFO (residual, already open): open question 3 (REPORT:198-202) - reused_check counts rather than maps, so
  a rep whose resumed turn 2 legitimately reused 0 AND another request reused once would pass; the nonce makes
  that shape unlikely and reused_per_rep carries the raw counts. Documented, not fixable without engine-log
  request correlation (rotation and the chats2 concurrency scramble the order). Carried as-is.

## Checked, no finding (the brief's checklist)

* Correctness: the three fixes do what the plan says, and the fix commits are exactly what FIX-REPORT says:
  bug 1 - the nonce sits at the VERY START of every prompt's first message and is a function of (rep, run)
  alone, never of the load (arms.py:188-206), so the exactness compare across a port's off/on arms stays
  valid; the resumed arm's turn 2 is the one allowed nonzero (arms.py:387-400); the regex matches the engine's
  real line (engines/qfn/src/program/generate.cpp:29068 - "saguaro serve: prompt %lld tokens = %lld reused +
  ..."; the chunk and RHB lines do not match - pinned); a violation raises -> the existing FAIL-LOAD machinery,
  the batch goes on. Bug 2 - the cross-partner off value was the only out-of-scope writer and the row_switches
  guard (ports.py:442-445) closes it; pon//cross/ still set the partner ON (the arm's own definition). Bug 3 -
  the median grades the row, every sample/min/max/spread rides the record (arms.py:327-349), run 0's sha stays
  the exactness anchor, the table cell says "[decode median of N, spread lo-hi]" (table.py:160-167), the
  figures pair each on-load with the baseline beside it (run_batch.py:1188-1193), results.json records the knob
  (run_batch.py:1150-1151), the dry-run estimate counts the N answers (run_batch.py:920-928).
* Feature OFF unchanged: re-ran scratch/check-schedule-identity.py at THIS HEAD - 22 cases (mangonel/mortar,
  default + every single-row --only/--except) name/kind/env/ports/config-identical pre-fix vs post-fix ("ALL
  IDENTICAL"); the only deltas are the documented baseline NOTE text and the deliberate step-0 p40 rows.
  --interleave off returns the schedule as built (ports.py:519-521); decode-reps 1 runs the arm once. The
  report's schedule dumps match live output exactly - I re-ran all of them: mortar plain (ten loads, the
  report's order), mortar --only sfx-skip (four loads, the two env keys), mortar --interleave (fifteen loads,
  baseline..baseline-6 + pon/sfx-skip then the three cross/), mangonel --interleave (eight loads), p40
  plain/--interleave/--except sm61-table.
* Locks/threads/stdout: the diff adds no lock and no thread (the chats2 arm's threads are pre-existing); the
  new prints are sequential single lines in main()/schedule_text; reused_note only appends to rec["notes"].
* Generated file: serve/qfn_engine.py is NOT in the diff (`git diff --name-only 46cd633e..HEAD`: the five
  bench files + the three reports only) - the report's "the generator was not needed" is correct.
* Tests really exercise the change: the plan's one module, run once CPU-only -
  /opt/llm/saguaro/.venv/bin/python bench/card-1310/test_card1310.py - "Ran 62 tests ... OK"
  (scratch/rereview/test-run.txt), matching FIX-REPORT's per-fix counts (61/61/62: LOW-1 +1, LOW-2 +0,
  LOW-3 +1 over the prior 60). The new classes pin every new pure decision (OutOfScopeTest incl. the real
  table, FoldDecodeTest, InterleaveTest incl. baseline_for's pairing and the table cell, FreshPromptTest,
  ReusedAssertTest incl. the LOW-1 note); the three hosts' --dry-run runs main() end to end off-card. No test
  reaches a port, a card or a real socket; temp files stay under scratch/.
* No paths outside the repo, no secrets: the diff adds no absolute path (the /tmp and /opt/llm strings are the
  pre-existing card-protocol text, unchanged); no key material (the key stays read-into-a-variable, never
  printed - pinned by test_read_key).
* Commits: one per step, named paths only (`git show --stat` on each of the four fix commits), no
  Co-Authored-By / Claude-Session / Assisted-by trailers or subjects (checked across the range); the worktree
  is clean and scratch/ is git-ignored.

## The GPU/card tests left to the manager (none was run here; no GPU build owed)

No engine, server or GPU code changed anywhere in the range, so no build or engine unit-test obligation rides
with it. The card witnesses the fixes owe (FIX-REPORT.md:87-108, plus the reused_per_rep check):

1. Bug 1: a read arm with --reps 2 or more on any box - every rep's engine-log slice must show "= 0 reused"
   on every request but the resumed arm's turn 2, and rep 2's read must no longer read 20-40K tok/s; also
   check record.json's reused_per_rep is NON-EMPTY for each rep (an empty list now also carries LOW-1's note
   in the record's notes).
2. Bug 2: a mortar run with --only on a subset - no load's test config may carry a switch outside the
   selection (the GFX12_DEFAULTS=0 witness: the loads' config.json env).
3. Bug 3: --decode-reps 3 on the unlocked P40 - the decode cell's median and spread, the samples in the
   record (and LOW-2's SUM-labelled budget note if the arm goes over); --interleave on the card - the baseline
   instances are real server starts (one record.json each under out/loads/) and each on-load's figure pairs
   with the baseline beside it.
4. The p40 rows' own A/B (sm61-table, sm61-expert-grp) - HELD until the manager decides MEDIUM-1's companion
   shape: with the flat companion as kept, neither the full schedule nor --except sm61-table puts
   SAGUARO_SM61_DEFAULTS=1 on expert-grp's arms (the companion is dropped by companions(), ports.py:361-367);
   and with both rows in scope --except sm61-table (or a table change) is owed regardless.
5. Open question 2 (REPORT:196-197): HOSTS["p40"]["grade_1310"] still says "NOTHING ... skip it for this
   batch" while the two p40 rows schedule three loads on p40 - kept byte-for-byte as the manager's copy has
   it; the manager may want it updated before the p40 run.

## How this re-review was carried out

Read the full range diff and every fix commit's own diff; re-verified the prior review's MEDIUM-1 claims live
(the p40 schedule plain / --except sm61-table, companions()' host-key lookup, the ref copy's byte-equality);
re-ran the plan's test module once (62 OK); re-ran scratch/check-schedule-identity.py at this HEAD (ALL
IDENTICAL over 22 cases); re-ran all five of the report's schedule dumps against the live CLI; checked the
engine's log line (generate.cpp:29068), Load's env copy (no aliasing in _interleaved, ports.py:524-544), the
commit list/trailers and the diff's file set. Nothing outside the worktree was read, listed or written; no GPU,
engine, server or nvidia-smi was touched; no sub-agents; no questions asked.