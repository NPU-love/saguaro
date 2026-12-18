# REVIEW-RESULT - p3-conformance-review (review of the int-p3d conformance-review run)

VERDICT: MERGE

Read-only review of `git diff 16db01c3afc789de9333b71beee67760b140a1d2..HEAD` against
PLAN-p3-conformance-review.md and REPORT-p3-conformance-review.md. The reviewed run is itself a
read-only conformance review of int-p3d: the coder changed no code and ran no test module (the plan
names none), so most standard code-review checks are not applicable and are marked as such below.

## What the diff is

`git diff 16db01c3af..HEAD` is one commit, `f846b92622`, adding `REPORT-p3-conformance-review.md`
(180 lines, +180/-0). The plan's actual deliverable, `REVIEW-p3-conformance.md` (572 lines), is
UNTRACKED, per the plan's own wording ("REVIEW-p3-conformance.md (untracked)"). I reviewed the
deliverable's substance - its per-item verdicts and file:line findings - first-hand against the tree at
this HEAD, plus the committed report.

## Standard checks (most N/A - the run changed no code)

- Correctness bugs: no code changed, so no new bug surface. The product is the review itself; I
  re-verified its load-bearing findings first-hand (next section) - all accurate.
- Behaviour with the feature OFF byte-identical: N/A - the only tracked diff is the added REPORT; the
  review is untracked; zero code diff.
- Locks / nested acquire / threads / stdout interleaving: N/A - no code.
- Generated file `serve/qfn_engine.py`: N/A - 0-line diff; the run touched neither it nor its source
  (`engines/qfn/serve/server.py`) nor ran `tools/saguaro/extract_qfn_engine.py`. The generated-file rule
  is trivially satisfied.
- Tests that really exercise the change: N/A - no code change, and the plan is read-only and names no
  test module, so the coder correctly ran none (REPORT "Tests run and their results": "None"). I ran
  none either (the plan names none). No test was changed from answered to refused/fails and no
  assertion was weakened - there were no test or code edits at all.
- Paths outside the repo / secrets: none. grep over both files for `/data`, `/tmp`, `/opt`, `/home`,
  `/Users` and for password/secret/token/key/private returned no real hits (the only "token" matches
  are the raw_alloc lint's allocation tokens, not credentials).

## Verification of the coder's findings (first-hand, this HEAD)

I spot-checked the review's load-bearing references; every one I checked is accurate:

- F9 (the step-3 give-back finding, the review's sharpest claim): `ExpertRamEvictable::releasable()`
  reports `tier_give_bytes(live, live, floor_)` - everything above the floor - at
  `engines/qfn/src/program/evict_experts.cpp:334-340`, while `FileExpertSource::relieve_ram_floor`
  returns 0 under guards `releasable()` does not mirror: exchange active / not ready
  (`engines/qfn/src/core/expert_source.cpp:3572`), pinned-unregistered cudaHostAlloc arena (`:3573`),
  Windows (`:3574-3575`), non-page-aligned arena (`:3583`). The "reports givable but gives 0" shape
  does survive the ledger at the evictable layer. CORRECT.
- `give_floor = 128` still compiled: `engines/qfn/src/program/generate.cpp:17856`; the evictable
  builder passes it as the staging ring "until p3-grow-path's Broker lands" (`generate.cpp:18136`,
  `:18170`). CORRECT.
- ClaimBook unwired: `claims.hpp` is included by `grow_path.hpp`, the tests and
  `tests/perf/step_overhead.cpp` only - never by `generate.cpp` (grep). Admission `slot_admit_fit`
  (`generate.cpp:19286`) and growth `slot_grow_or_end` (`generate.cpp:19478`) book no claim and call no
  `Broker::grow`. CORRECT.
- Pause/displacement unwired: `pause_path.hpp` is included by `pause_path_test.cpp` only;
  `generate.cpp` never calls `sched::displace` and emits no `BPAUSE`/`BRESUME` (only forward-reference
  comments at `generate.cpp:18629`, `:18926`). CORRECT.
- Ranks 1-4/6 have no holder: `generate.cpp:18660-18662` states it verbatim. CORRECT.
- RAM-tier raw allocations outside the lint: `posix_memalign` at `expert_source.cpp:4398`, `std::malloc`
  at `expert_source.cpp:4410`. CORRECT.
- `kRecentS = 120.0` provisional: `include/saguaro/config/tuning_table_generated.hpp:76`, with the
  generator comment "until the P0 agent-gap measurement sets the value" (`:69-75`). CORRECT.
- Binding start lines disclose copy as the arm: `engines/qfn/src/program/slot_binding.hpp:51-55`.
  CORRECT.
- Item 9, force_config withdrawn: no live `force_config` setting anywhere (only comments plus the
  warn-and-ignore handler at `engines/qfn/include/strata/core/settings_file.hpp:116-117`). CORRECT.
- `generate.cpp` is 32,419 lines, as the review's header states; `spec.lock` carries 35 `pending: P3`
  lines, matching the "every P3 rule pending" claim. CORRECT.

The review's PASS items (8, 9, 10, 11, 12) and its GAP items (1-7) are each backed by references that
resolve and say what the review claims. I found no WRONG finding in the coder's review and no
overstated PASS.

## Findings by severity

### Blockers / must-fix
None. No required plan item is missing or deferred by the coder; no test was weakened; no code, secret
or outside-repo path issue.

### Observations (informational - no action required to merge)
- O1 (disclosed by the coder, conformant to the plan): the plan's deliverable `REVIEW-p3-conformance.md`
  is left UNTRACKED, per the plan's explicit "(untracked)" wording. The run brief's "commit after each
  numbered step" is in tension with it; the coder resolved it (review untracked per the plan, REPORT
  committed per the brief) and disclosed it in the report's "Open questions" #5, preserving every
  finding's substance in the committed REPORT. This conforms to the plan as written, so it is not a
  defect against the coder. The manager may still want `git add -f REVIEW-p3-conformance.md` to put the
  primary product under version control (the int-p3a/b/c REVIEW-RESULT precedent tracks its reviews);
  that is a manager call, not a fix the coder owes.
- O2 (trivial): the review cites some files by bare filename (`expert_source.cpp`, `evict_experts.cpp`,
  `claims.hpp`) without the full repo path; its header defines G/QE/SRV/SG but not these. The filenames
  are unambiguous in the tree and every line number I checked is correct, so the citations resolve.
  Cosmetic.

## Plan conformance

| # | PLAN-p3-conformance-review.md requirement | Status |
|---|---|---|
| 1 | For each P3 PLAN item 1-12 (13 = waves E/F, out of scope): in int-p3d, which commits, which spec rules it claims (@rule tags, spec.lock), does the code do what the rule says, file:line cited | done - REVIEW-p3-conformance.md "Step 1", items 1-12 each PASS/GAP/WRONG with commits, rule ids and file:line; item 13 noted out of scope |
| 2 | Item 14: list every place generate.cpp still does memory policy itself | done - "Step 2", fifteen places with file:line, plus the libraries-with-tests PASS / "main() only calls them" GAP verdict |
| 3 | Memory ledger (MEM): can every byte be named by an owner; list anything allocated outside it; the expert RAM tier's give-back (givable-but-gives-0 vs the ledger) | done - "Step 3": the raw_alloc lint scope, the outside-the-ledger list (malloc/posix_memalign/mmap/kNoNode), and the give-back answer (old path replaced by the Broker, the mismatch survives at the evictable layer = F9) |
| 4 | Gaps CB2 should test that unit tests do not cover | done - "Step 4", twelve card/host-only gap areas |
| 5 | Deliverable REVIEW-p3-conformance.md (untracked): per item PASS/GAP/WRONG with refs + a short list of fixes needed before beta.4 | done - written (572 lines), untracked per the plan, with the F1-F12 fix list |
| 6 | REPORT committed (run brief: "until its report is committed") | done - commit f846b92622 adds REPORT-p3-conformance-review.md |

No item is absent from the table above and none is left for a later pass by the coder. The run is
read-only exactly as the plan requires: no code changed, no test module run (the plan names none), one
untracked deliverable and one committed report, `git status` clean besides the untracked review.

## Rules checked

none touched - the coder changed no code and ran no test module, so no rule's runtime outcome changed
and the feature-OFF path is byte-identical by construction. The rules the review itself checked against
(which I confirm are the right ids for the items it examines, per ref/SPEC-saguaro.md round 4 and
ref/DECISIONS.md): MEM-1..MEM-13, CTX-1/CTX-2/CTX-3/CTX-3a/CTX-7/CTX-8, LIFE-8/9/10/11/LIFE-I1/LIFE-I2,
SCHED-2/SCHED-3/SCHED-9/SCHED-9a/SCHED-11, DRAFT-3, DET-4, ERR-8/ERR-10/ERR-12, OBS-3/OBS-4,
PERF-7/PERF-9, PLAT-5, CFG-1, VER-1/VER-3/VER-4/VER-5/VER-6, and DECISIONS D-001..D-041. The review
also flags that ref/SPEC's CTX-3/CTX-7/MEM-11 force_config wording is stale against D-041 (the code
follows D-041; the SPEC text does not) - a docs gap (its F10), not a code gap.

## Mechanics

No GPU, no CUDA/HIP test binary, no engine started, no nvidia-smi. Worktree-contained: relative paths
only, nothing read/listed/written outside it. No test module run (the plan names none). No sub-agents.
No questions asked mid-run. No `cd`, no `git stash`, no `pkill -f`/`pgrep -f`. `REVIEW-RESULT.md` is the
only file I wrote; the coder's untracked `REVIEW-p3-conformance.md` is left untouched.