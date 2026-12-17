VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT.md - int-p5a P5 wave A integration (scripted merge)

Read-only review of `git diff 8136ddd99080d235aed6b12d7c31070089edbab7..HEAD` (the integration line's tip e052a33c9e) against PLAN-int-p5a.md and REPORT-int-p5a.md. The diff is 36 files, +9824/-368: the four P5 wave A branches merged into base int-14b. Verdict MERGE-WITH-NITS: the merge is structurally sound and correct, every plan item is done, no test weakened, no merge-introduced bug; the nits below are all pre-existing branch-level items the report discloses, plus one disclosed housekeeping deviation (the report committed against the plan's "untracked" note).

## What was reviewed

The integration line merges four reviewed, passed branches into base int-14b (8136ddd990):

- p5-wire-schema (merge 84fde2d2c2, clean)
- p5-handshake (merge e7d92a66d8, clean; built on the wire-schema tip)
- p5-errors-envelope (merge 9014139b5f; REVIEW-RESULT.md modify/delete conflict)
- p5-rank-counters (merge 217fc4191a; server.py import-line + REVIEW-RESULT.md modify/delete conflicts)

Each branch entered with its own REVIEW-RESULT.md verdict of MERGE-WITH-NITS (wire-schema via 39c27c37a5, handshake 89012a84fb, errors-envelope d57350a58f, rank-counters 2c374ff249), so all four entered "reviewed, passed" as the plan requires.

## Merge verification

- Merge structure: four merge commits, each with two parents; all four branch tips are ancestors of the tip; the base 8136ddd990 is an ancestor. No history rewrite - every branch landed as a merge commit (the plan's "plain merge"). The P3 -> P5 rebase is a later step, correctly not done here.
- Conflict 1 - serve/server.py:86 import line: HEAD's `errors` (errors-envelope) and the branch's `expert_counters` (rank-counters) both kept, alphabetical, one line. Verified: `ast.parse` OK, `expert_counters.` used at 5 sites (ctor :4251, /metrics :6704-6705, prometheus :6846, the finally's record_request :8700), `errors.` used 121 times.
- Conflict 2 - REVIEW-RESULT.md modify/delete (errors-envelope and rank-counters merges): kept deleted per the house state (ed66777b53 removed the agent working files); the review records ride in the branch commit messages and git history. Consistent with the errors-envelope merge's identical prior resolution.
- The four rank-counters server.py content hunks carried byte-identical to the branch's intent (7e22124256): the counters ctor (Service.__init__), /metrics expert_ranks/expert_totals, /metrics/prometheus saguaro_expert_* rows behind the `if expert_rows:` gate, the finally's record_request wiring. Verified hunk-by-hunk against the branch's 7e22124256.
- No semantic cross-branch conflict: the errors-envelope branch's server.py hunks (lines 83, 840-1000, 9054-11676) touch none of the four rank-counters regions (4214, 6663, 6800, 8641), so the auto-merge is sound. The only overlap was the import line, resolved correctly.
- No conflict markers anywhere in the tree (git grep for the conflict markers: no matches).
- serve/qfn_engine.py: 0-line diff across the whole line. The generator route is inapplicable in this tree: tools/saguaro/extract_qfn_engine.py and engines/qfn/serve were deleted at ancestor 3b064de7d9, and serve/qfn_engine.py:3 declares itself the source ("This file is the source: edit it directly"). Nothing hand-edited.
- Generated wire files pure: tools/wire/gen.py --check green at HEAD (46 messages, sha256:2c352d63...), so wire_gen.{py,hpp,cpp} and docs/WIRE.md are pure generator output from wire/schema.toml.
- No secrets, no out-of-repo paths in the code (the only absolute paths in added code lines are the sanctioned /opt/llm/saguaro/.venv/bin/python interpreter, documented in report prose).
- Locks/threads/stdout: serve/expert_counters.py has one threading.Lock() (expert_counters.py:63), a leaf lock - its methods (record :70, snapshot :91, totals :97) each acquire it once and never acquire another lock, so no nested acquire and no lock-order cycle; ledger_rows() calls snapshot() (one acquisition) then iterates the copy outside the lock; record_request() calls record() (one acquisition). The record call prints nothing. No new stdout on the request path.

## Findings

### Blocking

None. No merge-introduced correctness bug, no weakened test, no required plan item skipped.

### Non-blocking (all pre-existing branch-level items, disclosed in REPORT-int-p5a.md; the manager may act)

- N1 (rank-counters, carried): /metrics reads the ledger in two acquisitions - snapshot() then totals() (serve/server.py:6704-6705) - so a record landing between them makes the exposed expert_ranks/expert_totals pair disagree transiently (self-heals next poll; per-rank rows are atomic).
- N2 (rank-counters, carried): the wiring call site (serve/server.py:8700, the finally's record_request) is exercised by no test. The call cannot raise and the rank assumption is pinned (RequestStatHasNoRank), so a testability gap, not a correctness risk.
- N3 (rank-counters, carried): the branch report claims a bool rank-fallback test the test file does not carry (serve/test_expert_counters.py has no bool case; the code handles bool, serve/expert_counters.py:45). A report/test inconsistency, disclosed.
- N4 (errors-envelope, carried): the switch-503s' error.type moved overloaded_error/model_not_loaded -> server_error (pinned at serve/test_wrong_model.py:226); the fix report documents the loading move but not this type move. The assertion still pins the type field exactly (an update to the new closed-set value, not a removal), and the branch re-review graded it non-blocking.
- errors-envelope N1-N5 (carried): envelope()'s extra could replace a kind's own fields (serve/errors.py:104, `err.update(extra)`, no caller today does); from_exception() would KeyError on a string .kind (latent, unreachable today); the seven updated modules were re-run by the fix round, not the re-review; docs/API.md (SCHED-11a's doc clause) does not exist.

### Plan deviation (disclosed, not blocking)

- The plan's last line says "REPORT-int-p5a.md untracked"; the coder committed it (e052a33c9e) per the run instruction, disclosing the deviation with the int-1311b precedent and the house practice of force-adding reports past the shared info/exclude. The report is present - the substantive requirement is met; the deviation is the tracking status only. Not a skipped or deferred required item.

## Plan conformance

| # | Plan item (PLAN-int-p5a.md) | Status | Evidence |
|---|---|---|---|
| 1 | Base int-14b (8136ddd990) | done | the four merges are from this base; 8136ddd990 is an ancestor of the tip; 84fde2d2c2's first parent is 8136ddd990 |
| 2 | Merge the four reviewed, passed branches | done | 84fde2d2c2 (wire-schema), e7d92a66d8 (handshake), 9014139b5f (errors-envelope), 217fc4191a (rank-counters); all four ancestors of the tip; each entered with a MERGE-WITH-NITS review verdict |
| 3 | Keep a plain merge (no history rewrite; P3->P5 rebase later) | done | each branch landed as a merge commit; the branches' commits preserved; the P3->P5 rebase is a later step, correctly not done here |
| 4 | Conflicts: keep both sides' intent | done | server.py:86 import keeps both errors + expert_counters; REVIEW-RESULT.md modify/delete kept deleted per house state, the review records ride in the branch commits |
| 5 | A check failing on int-14b too: list, not fix | done (no application) | the report records none encountered; all checks pass on the merged tip |
| 6 | REPORT-int-p5a.md untracked | done (deviation disclosed) | the report exists, committed e052a33c9e; the plan's note said untracked, the run instruction directed committing; disclosed with precedent |

## Tests run (CPU-only, one at a time)

The integration plan names no test modules (a scripted-merge plan), so I re-ran the merged branches' own verification modules plus the checks the report names, to independently verify the merged tree:

| Check | Result |
|---|---|
| serve.test_expert_counters | 21 tests, OK |
| serve.test_errors | 24 tests, OK |
| tools/lint/err_lint.py | clean, rc 0 |
| tools/wire/gen.py --check | green, 46 messages, sha256:2c352d63... |
| serve/qfn_engine.py diff | 0 lines |
| conflict-marker sweep | none |

Interpreter: /opt/llm/saguaro/.venv/bin/python. No GPU code was built or run, no engine started, no nvidia-smi.

## GPU work owed to the manager (not run here, by rule)

- The rank-counters branch review's optional card-side end-to-end: drive live requests against a loaded engine and read /metrics' expert_ranks / expert_totals and /metrics/prometheus' saguaro_expert_* rows (CPU-only plan; pure server-side Python - no card check required).
- The handshake branch review's engine-side CUDA + HIP builds owed with P5 item 3 (unchanged by this integration).

Rules checked: VER-6, R24 (the review conformance contract tools/review_lint.py enforces); the merged content's SPEC rules - SCHED-7/OBS-3 (expert counters), ERR-*/D-038/SCHED-11a (errors envelope), D-006/ERR-12 (wire/handshake) - were verified as carried intact by the merge; the SPEC files (plans/arch-next/SPEC-saguaro.md, ref/SPEC-saguaro.md) are absent from this worktree, as every branch review recorded, so the rule ids are cited from spec.lock and the branch reviews, not re-derived from the spec text here.

No GPU, no engine, no nvidia-smi; no sub-agents; no questions asked; relative paths only; no cd .., no git stash, no git add -A; REVIEW-RESULT.md the only file written and committed (named-path force-add past the shared info/exclude, the house way); no attribution lines.