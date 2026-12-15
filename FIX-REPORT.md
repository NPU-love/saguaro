# FIX-REPORT.md - REVIEW-RESULT.md's findings, fixed (card-runner-fixes2)

Review: REVIEW-RESULT.md (verdict FIX-FIRST: one report defect, MEDIUM-1; the code diff mergeable).
This run fixed MEDIUM-1 and the three cheap LOW nits, one commit each; INFO-1/INFO-2 need no change
(informational - both are recorded below and in the report).  Everything CPU-only, inside the worktree:
the planner CLI run live to verify the companion mechanism (scratch/review-fixes/p40-sched*.txt), the
plan's one test module (bench/card-1310/test_card1310.py) run after each code fix - 61, 61, 62 tests,
all OK.  No GPU, engine, server or nvidia-smi was touched; no GPU build is owed (no engine/server/GPU
code changed - the fixes are runner-side and report-side).

## MEDIUM-1 (FIX-FIRST) - the report's open question 1 misdescribed the p40 companion collision - FIXED

Commit 055977e916 (REPORT-card-runner-fixes2.md only - the review's verdict: the code is not at fault).

* Open question 1 rewritten: the mechanism is now correct - companions() (bench/card-1310/ports.py:361-367)
  reads a companion as a HOST-KEYED block (`(p.get("companion") or {}).get(host)`), so sm61-expert-grp's
  FLAT companion (ports.py:165) is silently DROPPED and never enters base_env; there is nothing for the
  switch loop to write over.  The remedy is now the manager's decision on the companion's SHAPE (host-key
  the row's companion `{"p40": {...}}`, or teach companions() the flat block), with the review's caveat
  carried: with both rows in scope the switch loop still writes sm61-table's off over a host-keyed
  companion, so `--except sm61-table` (or a table change) is owed regardless - and `--except sm61-table`
  alone does NOT make the companion stand (SAGUARO_SM61_DEFAULTS stays unset; verified live:
  scratch/review-fixes/p40-sched-except.txt shows baseline {SM61_EXPERT_GRP=0} / on/sm61-expert-grp
  {SM61_EXPERT_GRP=1}).  The regression pin (p40 loads carry the companion) is noted as owed ONCE the
  manager decides the shape - not added here, because the shape decision is the manager's and the review
  says the row is kept byte-for-byte as the plan ordered.
* The p40 dump line completed: both keys on every load, matching live planner output -
  `on/sm61-table {SM61_DEFAULTS=1, SM61_EXPERT_GRP=0}` and
  `on/sm61-expert-grp {SM61_DEFAULTS=0, SM61_EXPERT_GRP=1}` (scratch/review-fixes/p40-sched.txt).
  The review flagged only the expert-grp line, but on/sm61-table's line was incomplete the same way
  (env_text lists both keys); both are now complete.
* No code change: companions() is pre-existing and unchanged by the reviewed diff, and the row's shape is
  the manager's call (changing it unasked would pre-empt that decision and alter the p40 schedule the
  manager's overnight A/B depends on).

## LOW-1 - reused_check passed vacuously on an empty/unparseable slice - FIXED

Commit 51b9ba83d2 (arms.py, run_batch.py, test_card1310.py).

* arms.py: new `reused_note(rep, counts, sent)` - when a rep SENT requests (`sent`) and its engine-log
  slice parsed ZERO lines, the note "the engine log's '0 reused' line was not found - the assertion
  checked nothing (the release may have reworded the line, or the arm shape emitted no per-request line)".
  A note, not a fail (the review offered either; the note is the cheap one and keeps the batch going -
  the nonce, the real fix, is on the prompts either way, and reused_per_rep still carries the empty list).
* run_batch.py run_load: the rep's arm records are materialised (`arm_recs`) so `sent=bool(arm_recs)` is
  known, and the note rides the record's notes.
* test_card1310.py: ReusedAssertTest gained test_reused_note_says_when_the_assertion_checked_nothing
  (the vacuous reused_check(0, []) == "" pinned, the note's words, and the two silent cases: lines parsed,
  or nothing sent).

## LOW-2 - the folded decode arm's summed wall was checked against a one-request budget - FIXED

Commit f8adfc2daa (run_batch.py).

* The review offered a per-sample check or a label; the label is the cheaper of the two and closes the
  note-quality gap: run_load's OVER BUDGET label for an arm carrying decode_samples now reads
  "arm decode512 of load <load> (the SUM of N answers, not one request's wall)", so the note can no
  longer be read as a clocks/box problem when every individual answer stayed inside budget.  The
  load's own --max-min check is untouched (it uses the load's wall either way).
* No test change: the label lives in run_load's wiring, which is card-only (INFO-1); fold_decode's
  decode_samples - what the label reads - is already pinned by FoldDecodeTest.

## LOW-3 - --decode-reps accepted 0 / negative values - FIXED

Commit 2193a2c450 (run_batch.py, test_card1310.py).

* main() now rejects `--decode-reps < 1` with a SystemExit right after parsing (the review's "reject
  < 1" option; 0 sent ONE answer - run_arms' gate is `decode_reps > 1` - while the dry run's estimate
  multiplied by 0, and a negative made the estimate's arm term negative).
* test_card1310.py: test_decode_reps_below_one_is_rejected (0 and -1 both raise SystemExit through
  rb.main's --dry-run path).

## INFO-1 - run_load's reused wiring and the decode-reps loop are exercised only on-card - NO CHANGE

Informational (the review: "noted so the manager knows the wiring's first witness is the card run, not a
test"); it matches the plan's test clause ("unit tests for the planner (no card)").  The new pure pieces
reused_note (LOW-1) and the rejection (LOW-3) ARE pinned; the mark/slice/assert wiring and the
repeated-answer loop still need the card witness (listed below).

## INFO-2 - the bug-2 guard's switch set is the whole table's - NO CHANGE

Informational: row_switches (ports.py:442) being "is this switch a row's ANYWHERE" rather than "in this
selection" is consistent with the plan's rule (another host's row is outside this batch's selection) and
no current row is affected (the review verified).  No code change; the report's bug-2 section and
OutOfScopeTest already state the rule.  Noted here for runtime-table readers, as the review asks.

## The GPU/card tests left to the manager (none was run here; no GPU build owed)

The review's list, unchanged by this run, plus the report's:

1. Bug 1: a read arm with --reps 2 or more on any box - every rep's engine-log slice must show
   "= 0 reused" on every request but the resumed arm's turn 2, and rep 2's read must no longer read
   20-40K tok/s.  Also check record.json's reused_per_rep is NON-EMPTY for each rep - an empty list now
   also carries LOW-1's note ("the assertion checked nothing") in the record's notes.
2. Bug 2: a mortar run with --only on a subset - no load's test config may carry a switch outside the
   selection (the GFX12_DEFAULTS=0 witness: the loads' config.json env).
3. Bug 3: --decode-reps 3 on the unlocked P40 - the decode cell's median and spread, the samples in the
   record (and LOW-2's SUM-labelled budget note if the arm goes over); --interleave on the card - the
   baseline instances are real server starts (one record.json each under out/loads/) and each on-load's
   figure pairs with the baseline beside it.
4. The p40 rows' own A/B (sm61-table, sm61-expert-grp) - held until MEDIUM-1's companion-shape decision
   is made: with the flat companion as kept, neither "--except sm61-table" nor the full schedule puts
   SAGUARO_SM61_DEFAULTS=1 on expert-grp's arms (the companion is dropped by companions()); the manager
   must first decide the shape (host-key the row, or teach companions() the flat block), and with both
   rows in scope --except sm61-table (or a table change) is owed regardless.
5. Open question 2: HOSTS["p40"]["grade_1310"] still says "NOTHING ... skip it for this batch" while the
   two p40 rows now schedule three loads on p40 - the text is kept byte-for-byte as the manager's copy
   has it; the manager may want it updated before the p40 run.

## Commits (this run, one per fix)

    055977e916  REPORT MEDIUM-1 - open question 1 corrected, the p40 dump line completed
    51b9ba83d2  LOW-1 - the zero-parsed-lines note (arms.reused_note + wiring + pin)
    f8adfc2daa  LOW-2 - the folded decode arm's SUM-labelled budget note
    2193a2c450  LOW-3 - --decode-reps >= 1 rejected (pin)
    (this report: the fifth)

Test module (the plan's, CPU-only, after each code fix): 61 / 61 / 62 tests - OK.  No other module run.
serve/qfn_engine.py untouched.  No paths outside the worktree read, listed or written; scratch/
(git-ignored) holds the verification output (scratch/review-fixes/).