# REVIEW-RESULT.md - review of card-runner-fixes2 (46cd633e..HEAD) against PLAN/REPORT-card-runner-fixes2.md

VERDICT: FIX-FIRST - one report defect must be corrected before the manager acts on it (MEDIUM-1 below);
the code diff itself is sound and mergeable as it stands. No code change is required for this verdict.

Reviewed: `git diff 46cd633e5928e82fa7eb8a025bfb82f61d97092b..HEAD` (5 commits: the p40 rows kept, bugs 1/2/3,
the report). Files: bench/card-1310/{ports,arms,run_batch,table,test_card1310}.py + REPORT-card-runner-fixes2.md.
Everything below was checked by running the code (CPU-only), not by reading alone; the verification scripts and
their output are under scratch/ (scratch/check-schedule-identity.py, scratch/test-run.txt, scratch/diff-*.txt).
No GPU, engine, server or nvidia-smi was touched; the one test module the plan names was run (60 tests, OK).

## MEDIUM-1 - the report's open question 1 misdescribes the p40 companion collision and its remedy does not work

REPORT-card-runner-fixes2.md:179-185 (open question 1) says sm61-expert-grp's companion
{"SAGUARO_SM61_DEFAULTS": "1"} (bench/card-1310/ports.py:165) "is set on BOTH its arms", that "the planner's
switch loop writes sm61-table's off value (0) over the companion", and that the manager should "grade
expert-grp with --except sm61-table (then the companion stands)". All three claims are wrong; verified live:

* companions() (bench/card-1310/ports.py:361-367) reads a companion as a HOST-KEYED block
  (`(p.get("companion") or {}).get(host)`). The kept row's companion is a FLAT block, so it is silently
  dropped: `companions("p40", [sm61-expert-grp row])` returns `{}`. The companion never enters base_env
  (ports.py:432), so there is nothing for the switch loop (ports.py:433-434) to write over - the mechanism
  the report describes does not happen. (companions() is the only companion path; it is pre-existing and
  unchanged by this diff, and the row is kept byte-for-byte as the plan ordered - the code is not at fault.)
* The remedy fails: with `--except sm61-table` the schedule is baseline {SM61_EXPERT_GRP: 0} /
  on/sm61-expert-grp {SM61_EXPERT_GRP: 1} (verified live) - SAGUARO_SM61_DEFAULTS stays UNSET, so "the
  companion stands" is false either way. The row's note ("issue #16 v2 ... on top of the sm_61 table") would
  not be honoured, silently: the manager would grade expert-grp believing the sm_61 table stands when it does
  not - the same class of wrong-measurement the three bugs in this plan exist to kill, and it costs an
  overnight card run to find out.
* The report's p40 dump (REPORT-card-runner-fixes2.md:156-157) shows "on/sm61-expert-grp {SM61_EXPERT_GRP=1}",
  but the load's real env is SAGUARO_SM61_DEFAULTS=0 + SAGUARO_SM61_EXPERT_GRP=1 (both keys; env_text lists
  both) - the dump line is incomplete, consistent with the mistaken mechanism story.

What is right in open question 1: the warning that "the two rows cannot both be honoured in one schedule"
(with both rows in scope, expert-grp's arms do run with SM61_DEFAULTS=0 - verified), and the "or change the
table" option. Fix required: correct open question 1's mechanism and remedy (the companion is dropped by
companions()' host-key lookup, so --except sm61-table does NOT make it stand; the manager must either
host-key the row's companion - {"p40": {...}} - or teach companions() the flat shape, and with both rows in
scope the switch loop still overwrites a host-keyed companion, so --except sm61-table or a table change is
owed regardless), and complete the dump line. No test pins the companion's APPLICATION (test_1310_table_shape
pins the row's data only), so nothing in the suite contradicts a fix; a pin that the p40 loads carry the
companion would be the regression test once the manager decides the shape.

## LOW-1 - reused_check passes vacuously when the engine log slice carries no parseable line

bench/card-1310/arms.py:387-399: an empty or unparseable slice yields counts=[] and "" (verified:
reused_check(0, []) == ""). The plan's "assert '0 reused' from the engine log" then silently degrades to a
no-op - e.g. if a release rewords the engine's line (arms.py's own docstring, arms.py:46-48, warns the wording
changes between releases), or an arm shape whose requests emit no per-request line. The nonce (the real fix)
still prevents the bug, and the mitigation is present: run_batch.py:746 records the raw counts per rep
(reused_per_rep), so a manager reading the record sees [] - but nothing in the run SAYS the assertion found
nothing to check. Cheap hardening: when a rep sent requests and the slice parsed zero lines, append a note
("the engine log's '0 reused' line was not found - the assertion checked nothing") or fail the rep. The
report's open question 3 (REPORT-card-runner-fixes2.md:188-192) covers the count-vs-map tradeoff but not
this empty-slice case.

## LOW-2 - the folded decode arm's summed wall is checked against a one-request budget

fold_decode's wall_s is the SUM of the N answers (bench/card-1310/arms.py:338) and run_load checks every arm's
wall against --max-arm-s, "one request's budget" (bench/card-1310/run_batch.py:741-744, default 300 s): on a
slow card the OVER BUDGET note can fire on the folded decode arm though every individual answer stayed inside
budget - the note would then read as a clocks/box problem that is not one. The report documents this (open
question 4, REPORT-card-runner-fixes2.md:193-196) and the load's own --max-min check is unaffected, so this
is a note-quality issue, not a wrong figure; a per-sample check (or a label saying the budget is the sum)
would close it.

## LOW-3 - --decode-reps accepts 0 / negative values without validation

bench/card-1310/run_batch.py:961-964 takes any int. --decode-reps 0: run_arms' gate is `decode_reps > 1`
(bench/card-1310/arms.py:367), so the arm sends ONE answer while estimate() multiplies by 0
(bench/card-1310/run_batch.py:916-918) - the dry run's estimate says the decode arm costs 0 s and the real
run sends one (verified: estimate(..., decode_reps=0) returns per_load = EST_LOAD_S alone). Negative values
make the estimate's arm term negative. One line (reject < 1, or clamp to 1 with a note) closes it; the
manager will not hit it by accident, hence LOW.

## INFO-1 - run_load's reused wiring and the decode-reps loop are exercised only on-card

The per-rep mark/slice/assert wiring (bench/card-1310/run_batch.py:733-750) and run_arms' repeated-answer
loop (bench/card-1310/arms.py:366-372) need a server, so no unit test reaches them; the tests pin the pure
decisions (rep_prompts, reused_counts/reused_check, fold_decode, _interleaved/baseline_for, the out-of-scope
rule, the table cell) and run_batch.main end to end via the three hosts' --dry-run
(bench/card-1310/test_card1310.py:295-308). That matches the plan's test clause ("unit tests for the planner
(no card)") and the report lists the card work owed - noted so the manager knows the wiring's first witness
is the card run, not a test.

## INFO-2 - the bug-2 guard's switch set is the whole table's, not the host's or the selection's

row_switches (bench/card-1310/ports.py:442) is built from all of PORTS, so a cross partner that is a row on
ANY host stays unset in this host's loads. That is consistent with the plan's rule ("out-of-scope switches
stay unset" - another host's row is outside this batch's selection) and no current row is affected (verified:
no partner of any real table row is a row's switch), but a runtime-table reader should know the guard's
scope: it is "is this switch a row's anywhere", not "in this selection".

## Checked, no finding (the brief's checklist)

* Correctness: the three fixes do what the plan says. Bug 1 - the nonce sits at the VERY START of every
  prompt's first message, is a function of (rep, run) alone, never of the load (arms.py:197-206), so the
  exactness compare across a port's off/on arms stays valid; per-load session folders
  (tools/card_tests/cardrun.py:220-237, out/loads/<load>/sessions) plus one fresh server per load mean rep 0's
  identical prompt cannot hit another load's kept conversation; the resumed arm's turn 2 is the one allowed
  nonzero (arms.py:393). The regex matches the engine's real line (engines/qfn/src/program/generate.cpp:29068;
  the "prompt chunk ..." lines do not match). cardrun.log_mark/read_log exist (tools/card_tests/cardrun.py:425,
  435) and the logs only grow, so the per-rep mark is sound. A violation raises -> the existing FAIL-LOAD
  machinery (run_batch.py:1153-1156), the batch goes on. Bug 2 - the cross-partner off value was the only
  writer of an out-of-scope off (the switch loop writes in-scope rows only, ports.py:433-434; pon/cross set
  the partner ON, which is the arm's definition); the guard (ports.py:445) closes it and the real table's env
  is unchanged (next bullet). Bug 3 - median graded, samples/min/max/spread in the record and the table cell
  (table.py:161-167), run 0's sha kept as the exactness anchor (arms.py:331-335); the interleave re-orders
  A B A B with distinct baseline instances (ports.py:524-544, Load copies its env/ports, no aliasing), the
  figures pair each on-load with its bracket (run_batch.py:924-938, 1177-1181), results.json records the knob
  (run_batch.py:1138-1139), and the dry-run estimate counts the N answers.
* Feature OFF unchanged: with --interleave off the schedule is returned as built (ports.py:519-521); with
  decode-reps 1 the arm runs once (arms.py:371-372). And on the REAL table the fix changes no env at all:
  scratch/check-schedule-identity.py compared the pre-fix (46cd633e) planner against the current one over
  22 cases (mangonel/mortar, the default schedule and every single-row --only and --except) - every load's
  name, kind, env, ports and config keys identical (the only delta is the baseline's NOTE text, which the
  report documents; the p40 host's three loads are the deliberate step-0 addition, the pre-fix table having
  no p40 row). The report's schedule dumps match live output exactly (mortar plain and --interleave, mangonel
  --interleave, p40, --only sfx-skip's two env keys; scratch/card-runner-fixes2/schedule-after-mortar.txt
  diffs clean against the live CLI).
* Locks/threads/stdout: the diff adds no lock and no thread (the chats2 arm's threads are pre-existing and
  print nothing); the new prints are sequential single lines in main()/schedule_text.
* Generated file: serve/qfn_engine.py is NOT in the diff (git diff --name-only: the six files above only);
  the report's "the generator was not needed" is correct.
* Tests really exercise the change: the plan's module run -
  /opt/llm/saguaro/.venv/bin/python bench/card-1310/test_card1310.py - "Ran 60 tests ... OK" (scratch/test-run.txt),
  matching the report's per-step counts (44/44/49/53/60, verified against the test file at each commit). The
  new classes pin every new pure decision (OutOfScopeTest incl. the real table, FoldDecodeTest,
  InterleaveTest incl. baseline_for's pairing and the table cell, FreshPromptTest, ReusedAssertTest incl. the
  resumed-turn-2 exception and the chunk-line non-match). No test reaches a port, a card or a real socket
  (the HTTP calls are stubbed; the one real connect is 127.0.0.1:1, refused by design); temp files stay under
  scratch/ (test_card1310.py:64-69).
* p40 rows kept: byte-for-byte identical to the manager's ref copy (diff of the sm61 rows: identical), and
  ref/card-1310-current/ports.py.orig-p40 is byte-identical to the pre-rows bench file, so the rows are the
  only delta - as the report says. The two moved test pins match the rows.
* No paths outside the repo added (the /tmp and /opt/llm strings in the diff are the pre-existing card-protocol
  text, unchanged); no secrets (the key stays read-into-a-variable, never printed - pinned by test_read_key).
* Commits: one per step, named paths only, no Co-Authored-By / Claude-Session / Assisted-by lines; the worktree
  is clean (git status empty; scratch/ is git-ignored).

## The GPU/card tests left to the manager (none was run here)

No GPU code changed, so no build or engine unit-test obligation rides with this diff. The card witnesses the
fixes owe (the report's list, REPORT-card-runner-fixes2.md:161-175, plus the two additions marked *):

1. Bug 1: a read arm with --reps 2 or more on any box - every rep's engine-log slice must show "= 0 reused"
   on every request but the resumed arm's turn 2, and rep 2's read must no longer read 20-40K tok/s.
   * Also check record.json's reused_per_rep is NON-EMPTY for each rep - an empty list means the assertion
   checked nothing (LOW-1).
2. Bug 2: a mortar run with --only on a subset - no load's test config may carry a switch outside the
   selection (the GFX12_DEFAULTS=0 witness: the loads' config.json env).
3. Bug 3: --decode-reps 3 on the unlocked P40 - the decode cell's median and spread, the samples in the
   record; --interleave on the card - the baseline instances are real server starts (one record.json each
   under out/loads/) and each on-load's figure pairs with the baseline beside it.
4. The p40 rows' own A/B (sm61-table, sm61-expert-grp) - the manager's overnight obligation, unchanged by
   this run. * BUT do not run expert-grp on the strength of open question 1's first remedy until MEDIUM-1 is
   settled: with the flat companion as kept, neither "--except sm61-table" nor the full schedule puts
   SAGUARO_SM61_DEFAULTS=1 on expert-grp's arms (the companion is dropped by companions()); the manager must
   first decide the companion's shape (host-key the row, or teach companions() the flat block) - and note
   that with both rows in scope the switch loop writes sm61-table's off over a host-keyed companion, so
   --except sm61-table (or a table change) is owed regardless.
5. Open question 2 (HOSTS["p40"]["grade_1310"] still says "NOTHING ... skip it for this batch" while the two
   p40 rows now schedule three loads on p40 - REPORT-card-runner-fixes2.md:186-187): the text is kept
   byte-for-byte as the manager's copy has it; the manager may want it updated before the p40 run.

## How this review was carried out

Read the full diff and the current files; ran the plan's test module (CPU-only, once); ran
scratch/check-schedule-identity.py (pre-fix vs post-fix planner over 22 real-table cases); ran the planner
CLI live (mortar plain/--interleave/--only, p40 plain/--interleave, mangonel --interleave) and diffed the
outputs against the report's dumps; checked companions()/companions() usage, the engine's log line
(generate.cpp:29068), cardrun's log_mark/read_log and the per-load session folders, the argparse help
rendering ("%%" -> "%"), the commit list and paths, and the ref copy's byte-equality. Nothing outside the
worktree was read, listed or written; no GPU anything was run.