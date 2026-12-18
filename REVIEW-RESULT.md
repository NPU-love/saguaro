VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT - gate-run-preflight (the G-gate preflights' two refusals + the CLAIM tag shape)

Read-only review of `git diff 16db01c3afc789de9333b71beee67760b140a1d2..HEAD` (4 files, +406/-27:
tools/gate/run.py, tools/gate/test_gate_run.py, tools/gate/test_gate_fold.py,
REPORT-gate-run-preflight.md) against PLAN-gate-run-preflight.md and REPORT-gate-run-preflight.md.
Four commits, one per plan item plus the report: `b6e8f8fee6` (item 1, the clock CSV parse),
`7d6e68a46a` (item 2, the clean-build binding), `b0290ee834` (item 3, the CLAIM tag shape),
`2afa34ebe5` (the report). No attribution trailers in the range (verified). Working tree clean at
review time; branch `saguaro/q1-gate-run-preflight` on the plan's base (int-p3d tip).

## Verdict

MERGE-WITH-NITS. Both of the plan's refusals are fixed as its words ask, the CLAIM tag shape is said
where an operator hits it, the plan-named host suite re-ran green here (55 + 42 OK, CPU-only, one at
a time, empty CUDA_VISIBLE_DEVICES), and no test was weakened - the word-based clock tests keep their
shapes and the new tests ADD the real locked and idle CSV outputs, the pin-source matrix, and the
binding matrix over all six landed gates. One low-severity robustness bug in the new parser (N1) and
two disclosed reading questions for the manager (N2, N3); none blocks a merge.

## What was checked, and how

- **Correctness.** `clocks_state` (tools/gate/run.py:276-310) re-read line by line: rc != 0 -> unknown
  (a failed command cannot vouch); a plain "unlocked"/"not locked" word still -> False (the pre-existing
  path kept and still tested, run.py:289-291); no pin -> unknown; a CSV line that does not parse
  (<2 fields, no "MHz" on field 2), a card off the pin, an empty answer -> unknown; every card at the
  pin -> True. `clock_pin` (run.py:263-273): env wins, malformed env is unknown not a silent
  fall-through, else the table. `clocks_refusal` (run.py:343-349) threads the pin and the unknown
  refusal names the pin (or both sources) - the pin is never hard-coded in the check, as the plan
  requires. The binding (run.py:409-417): `gate in TIMING_GATES` -> the old `clean_build_refusal`
  path verbatim; else an ok row with the NOT_A_TIMING_GATE detail (run.py:92-95); no marker is faked
  anywhere (nothing writes build/<engine>.clean + <engine>.stamp; grep of the diff shows no writer
  added). GS's bound path is byte-for-byte the pre-change code.
- **Behaviour with the change OFF / unchanged paths.** There is no feature flag - the diff is the fix
  itself. What must not change did not: the GS bound path (run.py:409-412 is the old call unchanged),
  the word-based "unlocked" refusal, the AMD / single-card / unknown-host skips (run.py:332-342
  untouched), the CLAIM tag matching (run.py:221 untouched - only the fix string's wording changed),
  and every gate module: the diff touches only run.py and the two test modules (diff --stat verified;
  g0.py...g4.py, serve/, CMake all untouched). `serve/qfn_engine.py` is not in the diff - the
  generated-file rule is trivially satisfied (no engine file changed at all).
- **Locks / threads / stdout.** No locks and no threads in the changed code (none in run.py at all);
  main()'s line printing is unchanged (flush=True per line, run.py:622-623). Not applicable beyond
  that.
- **Tests that really exercise the change.** The locked fake is now the REAL locked CSV
  (test_gate_run.py:60-71); new: the real idle output refuses (test_gate_run.py:313), a partially
  pinned card refuses (:321), the pin matrix incl. empty / no-commas / wrong-pin / rc-failure
  (:327-337), the env-vs-table source incl. the malformed-env case (:339), the untabled multi-card
  NVIDIA host refusing with both sources named then passing with the env pin (:358); the CLAIM shape
  test drives main(--help) with the argparse wrap normalised (:257). test_gate_fold.py: the binding
  matrix over all six landed gates (:442), G4's judge run passing end to end with the detail in its
  result JSON (:459), GS/G2/G3 each still refusing without the marker and writing no result JSON
  (:472, :484, :494). Re-run here: test_gate_run.py 55 tests OK in 0.84 s, test_gate_fold.py 42
  tests OK in 0.31 s - matching the report to the digit (logs under scratch/review-gate-run-preflight/).
- **No paths outside the repo, no secrets.** Every fake lands under scratch/gate-tests-<pid> and
  scratch/gate-fold-tests-<pid> (both modules, cleaned in tearDown/tearDownClass); the STATUS_FILE
  seam is faked in every CLI test (test_gate_run.py:619-629, test_gate_fold.py:109-116); the diff
  carries no secret and no absolute path beyond the pre-existing STATUS_FILE constant and the doc
  references. No GPU, engine or nvidia-smi ran for this review either.

## Findings by severity

- **N1 (LOW, correctness robustness) - a malformed clock field crashes the parser instead of
  answering unknown**: tools/gate/run.py:302-305. The regex `^([\d.]+)\s*mhz$` admits multiple dots,
  and `float(m.group(1))` is uncaught: `clocks_state(0, "0, 15..90 MHz, ...", 1590)` raises
  `ValueError: could not convert string to float: '15..90'` (reproduced here with the sanctioned
  venv python). The plan's contract is "unknown on anything else" - a traceback through gs_checks ->
  run_gate -> main is neither a refusal nor a pass. It fails LOUD, never answers a false "locked",
  and needs a root-owned helper to print malformed CSV, so it does not block: wrap the float() in the
  same unknown branch (or tighten the regex to `\d+(\.\d+)?`). Not covered by a test.
- **N2 (NIT) - a malformed SAGUARO_CLOCK_PIN_MHZ is reported as "no pin named"**: run.py:346-349.
  When the env names a malformed value, clock_pin returns None and the refusal says "no pinned SM
  clock is named for host ... - SAGUARO_CLOCK_PIN_MHZ or a HOST_CLOCK_PINS row", though the env IS
  set (badly). The fix line still leads the operator to the right lever; a "the env pin is malformed"
  wording would be exact.
- **N3 (MANAGER'S CALL, disclosed by the coder) - G2 and GS bound beyond the plan's literal
  "(G3 and the timing steps)"**: TIMING_GATES = ("GS", "G2", "G3") (run.py:91). The plan names G3
  and the timing steps and requires G4/GM to run unbound - which is done exactly - but also says
  "binds only gates that report numbers", and G2's result JSON carries kl_mean/floor_mean (PERF-8:
  numbers only from known builds); GS is the stamp gate, for whom the clean-build check IS the
  purpose. REPORT-gate-run-preflight.md's open question 1 discloses the reading and the one-word
  change back. The review agrees with the reading; the manager should ratify it.
- **INFO**: the plan's "G4/GM behaviour steps run with the check listed as 'not a timing gate'" is
  only half-exercisable - GM is still refused as pending (run.py:498-499, P0 item 3 has not wired
  it), so GM cannot reach gs_checks at all; when it is wired, its gate name is not in TIMING_GATES
  and it lands on the unbound branch by construction. G0/G1 are likewise unbound, consistent with
  "the gates that report numbers" (byte-equality and greedy identity are verdicts, not numbers).

## Plan conformance

| # | Plan item | Status | Commit / evidence |
|---|---|---|---|
| 1 | Clock lock: parse the real per-card CSV; locked only when every card reads the pinned SM clock; pin from SAGUARO_CLOCK_PIN_MHZ or a per-host table, never hard-coded; unknown on anything else; tests with both real outputs (locked + idle) | done | `b6e8f8fee6` - run.py:263-310, 343-354; test_gate_run.py:60-71, 313-378; re-run green here (55 OK) |
| 2 | Clean-build check binds only the gates that report numbers; G4/GM run with the check listed as "not a timing gate" in the result JSON; no faked marker | done (with the disclosed reading, N3 - G2/GS bound as "gates that report numbers"; G4/GM unbound exactly as the plan says, GM pending by P0 item 3) | `7d6e68a46a` - run.py:91-95, 409-417; test_gate_fold.py:442-499; no marker writer in the diff; re-run green here (42 OK) |
| 3 | The CLAIM tag check's wanted shape "CLAIM gate-<G>-<host>:" said in --help and in the refusal's fix line | done | `b0290ee834` - run.py:225-227, 612-615; test_gate_run.py:257-266 |
| 4 | Host suite tools/gate/test_gate_run.py + test_gate_fold.py green; no card time | done | re-run by this review, one at a time, CPU-only, empty CUDA_VISIBLE_DEVICES: 55 OK / 42 OK; no GPU touched |
| 5 | Answer REPORT-p0-gate-run.md's open question 1 (the status wording; adjust clocks_state if it differs) | done | report section 4; the open question's text verified from git history (6be4b1991a:REPORT-p0-gate-run.md:68-70); clocks_state adjusted to the CSV shape per item 1; the live-tool confirmation on mangonel is a GPU item owed to the manager (report section 5) |

No required item skipped or deferred; nothing to send to the manager as FIX-FIRST. No test was
changed from "answered" to "refused/fails" and no assertion weakened (the locked fake swapped to the
real CSV is a strengthening; the word-path tests keep their assertions, test_gate_run.py:334).

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md and ref/ are absent from this worktree,
as in the int-p3c/int-p3d reviews; the diff's own rule references - PERF-6, PERF-8, VER-4, D-028,
D-041 - taken at face value from the branch records and re-verified against the code they name).

GPU work owed to the manager: the report's section 5 list stands as written (the real mangonel
locked/idle clock parse through GS and G4, the refusals on a real host, the bound gates' real runs
once build-stamp-1310 merges, the mortar/p40/paul/mac skip notes, one card number end to end) -
none run or repeated here.

tools/review_lint.py: OK (run on this file). REVIEW-RESULT.md the only file written and committed
(named-path add); no code edited; no GPU/engine/nvidia-smi; relative paths only (the one
/opt/llm/saguaro/.venv/bin/python is the documented venv python); logs under
scratch/review-gate-run-preflight/; no sub-agents; no questions asked; no cd/cd .., no git stash, no
pkill -f/pgrep -f; no Co-Authored-By / Claude-Session / Assisted-by lines.