# REVIEW-RESULT.md — int-p11a local agent review: MERGE

Verdict: **MERGE**. Read-only review of `git diff 0befbe9e0d7daaf3f13a1dc551460d29534b091e..HEAD`
(the split-a merge 17d312ecc1, the split-a nit folds d616259433/7e94956bc4, the split-b merge
be11923de2, the split-b nit folds 4ee6806ad0/3c823ae30d, the two integration fixes 981e6ad262/
76d4fdb759, the task-file removal d82c1862df, the report ccf55e8e73; 20 files +1868/-1875) against
PLAN-int-p11a.md and REPORT-int-p11a.md. No high, medium or low finding: every plan item is done,
the merge is verified faithful mechanically, and both suites re-run by me at HEAD match the
documented baseline exactly.

## What I verified independently (file:line throughout)

**Merge structure.** 17d312ecc1's parents are `0befbe9e0d` + `27e4f0dde1`; be11923de2's are
`7e94956bc4` + `33ce33a294`; both branch tips are ancestors of HEAD; no rewrite (the plan's
merge-in-order holds; the split-a merge was pre-existing and verified, per REPORT-int-p11a.md:10-14).

**The conflict resolution is the exact union, not a hand-merge.** I re-did the coder's mechanical
check: the merged serve/server.py's +/- line set against the pre-merge HEAD equals base-vs-split-b
**exactly** (321 lines, set-equal — scratch/int-p11a-review/merge-vs-premerge.txt vs
base-vs-splitb.txt), and against split-b equals base-vs-split-a **exactly** (695 lines, set-equal).
The import block is the union: serve/server.py:86 carries split-b's `admin, auth` on the
`from serve import` line and serve/server.py:87 keeps split-a's `from serve.gpu_map import
nvml_pids` re-import. `import serve.server, serve.admin, serve.auth, serve.metrics,
serve.vision.elastic` is clean with CUDA_VISIBLE_DEVICES empty.

**Move-only fidelity (spot re-verification; the branch reviews did the full mechanical pass).**
serve/admin.py, serve/auth.py, serve/test_route_auth.py are byte-identical to split-b's tip
(33ce33a294); serve/vision/__init__.py, serve/gpu_map.py, serve/test_read_heartbeat.py
byte-identical to split-a's tip; serve/metrics.py and serve/vision/elastic.py differ from split-a's
tip only by the two folded nits (docstring + trailing whitespace). Normalised diff of the four
core admin bodies vs base serve/server.py:4939-5018 (set_context, _restart_with, _reload,
_save_context): only `self.` -> `svc.`, the svc-first helper call shapes
(`_restart_with(svc, n)`, `_save_context(svc, n)`, `target=_reload, args=(svc, ...)`) and the def
line — bodies verbatim. auth.note_priority_cap (serve/auth.py:59-69) keeps the lazy
`from serve.server import PRIORITY_NAMES` (no import cycle) and the once-per-key `_cap_said` line.

**The Service's thin delegators stay** (the plan's rule): admin at serve/server.py:4793-4973
(set_context/set_port/network_info/set_allow/models_info/model_settings/switch_model/delete_model/
finish_delete), the auth door at serve/server.py:9257-9271 (`_authorized` keeps the `_auth_key`
reset, the no-key pass and the ERR-3 refusal, delegating the check to `auth.check_key`),
`_response_owner` at :9270, `_note_priority_cap` at :4479, metrics at :5922/:6063 (via
`self.metrics_tracker`, built at :4312), vision at :4667-4701 (via `self.vision_lifecycle`, built
at :4311).

**Locks, threads, stdout.** `_reload` keeps the fifo -> status_lock order (serve/admin.py:64-65,
:151); status_lock is never nested inside itself (:43 and :86 are standalone blocks); the daemon
thread spawns keep their shapes (serve/admin.py:49, :143; serve/vision/elastic.py:176); every moved
print keeps flush=True (16 in serve/admin.py; the two metrics.py prints at :258-259 and :268-269
carry it on the continuation line). No new lock, no new thread, no stdout interleaving change.

**Feature-OFF behaviour unchanged.** This is a pure move-only refactor (no flag, no new path); the
route-auth pin — the auth behaviour table — passes byte-identical, and the full serve suite is
green (below). The two integration fixes touch only a test's fake wiring
(tools/test_setup_qfn.py:2088, :2122 — adds `vision_lifecycle = VisionLifecycle(self)`, every
assertion unchanged) and the attribution tables (config/env_reads_allow.txt +serve/admin.py
SAGUARO_MOCK_RELOAD_S/SAGUARO_RESTART_ON_UPDATE, -the stale serve/server.py line — the read itself
lives at serve/admin.py:59 and nowhere else in serve/; tools/test_cfg7_completeness.py:247-250 pins
admin.py's two config reads keyed exactly as server.py's). No test changed from answered to
refused/fails; the KEY_PINS gain strengthens the scan.

**Generated files.** serve/qfn_engine.py: 0-line diff vs base; engines/qfn/serve is absent, so the
extract_qfn_engine.py rule never engaged. config/env_reads_allow.txt is the only other generated
file touched and it moved via its house tool: `tools/check_env_ban.py` rc 0 on the final tree
(3119 reads, 2266 pairs — re-run by me).

**Tests — re-run by me, CPU-only, one module at a time** (/opt/llm/saguaro/.venv/bin/python,
TMPDIR=scratch, CUDA_VISIBLE_DEVICES empty): serve.test_route_auth **8 OK** (the plan's "must pass
unchanged" holds in the strong sense — the file is byte-identical to split-b's pin); tools.
test_setup_qfn **219 OK skipped=1**; tools.test_cfg7_completeness **15 OK**; tools.
test_check_env_ban **11 OK**; the full serve suite at HEAD (`unittest discover -s serve`) **Ran
2294, OK, skipped=24** — zero failures, zero errors, the plan's two load-flaky subprocess tests
passed in-suite (scratch/int-p11a-review/serve-suite-rerun.log); the tools suite at HEAD **Ran
3361, failures=5, errors=2, skipped=33** — exactly the documented pre-existing set int-p5b
recorded, re-triaged in my log (glm_oracle/shards import errors; api_doc's /slots/ family;
rename_upstream x2; repo_tidy; setup_ling's ZFS-mtime sha256 flake — all environmental or carried
by disclosure). The `FAIL: the on arm's mean KL ...` line in my log is the ds4_w4a8_kl tool's own
verdict stdout inside a passing synthetic test — the unittest summary's failures=5 is fully
accounted for by the five `FAIL: test_*` lines. 2294 = the base's 2286 + the 8 route-auth tests,
and `git diff 3c823ae30d..HEAD -- serve/` is empty, so the coder's serve-suite run and mine cover
the same tree. err_lint rc 0 on all six moved/merged modules; layering warn-only rc 0, 7 edge
classes.

**Task files, hygiene.** d82c1862df git rm's six named-path agent files; the tree carries none
(MERGE-STATUS.md and .merge-rc left untracked as found — git status shows only those two). No
secrets, no out-of-repo paths in the diff (scanned); no Co-Authored-By / Claude-Session /
Assisted-by lines on any commit (scanned); every commit touches only its intended files; the
brief's own rules held on both sides (no cd/stash/pkill/pgrep, relative paths, scratch/ for logs).

## Plan conformance

| # | PLAN-int-p11a.md item | Status |
|---|----------------------|--------|
| 1 | Base: int-p5b | done — 0befbe9e0d is the first parent of the split-a merge and an ancestor of HEAD |
| 2 | Merge saguaro/q1-p11-server-split-a (metrics + vision) | done — 17d312ecc1, parents 0befbe9e0d + 27e4f0dde1, real merge verified; pre-existing from the interrupted run, verified not redone (REPORT-int-p11a.md:10-14, disclosed deviation 3) |
| 3 | Merge saguaro/q1-p11-server-split-b (admin + auth, with the route-auth table test) | done — be11923de2, parents 7e94956bc4 + 33ce33a294, real merge verified |
| 4 | Read each REVIEW-RESULT.md, fold the nits as separate commits | done — split-a N1 d616259433, N2 7e94956bc4, N3 recorded in REPORT-int-p11a.md:51-56 (its target file REPORT-p11-server-split-a.md left the tree at the split-a merge and is excluded past the shared info/exclude, so there is no tree file to fold into; the correction's substance — all three p3 branches carry the prometheus() hunks, prometheus() byte-unchanged vs base — is recorded); split-b N1 4ee6806ad0 (all five spots re-pointed: serve/server.py:11893, serve/models.py, serve/test_dashboard.py x2 — comment-only, verified), N2 3c823ae30d (report text; the file later left the tree with the other agent files), N3/N4 process disclosures carried in REPORT-int-p11a.md:71-74 with nothing in the tree to change |
| 5 | Resolve the server.py conflicts keeping both moves; the Service's thin delegators stay | done — the union verified by exact line-set equality in both directions (above); delegators present at serve/server.py:4793-4973, :9257-9271, :4479, :5922, :6063, :4667-4701 |
| 6 | Serve suite (the 2 load-flaky tests rerun alone if they are the only failures) | done — coder's run at 3c823ae30d (scratch/int-p11a/serve-suite.log: Ran 2294 OK skipped=24); my re-run at HEAD: Ran 2294 OK skipped=24, zero errors; the two flaky tests passed in-suite, no rerun owed |
| 7 | Tools suite | done — first run found four beyond-base regressions; the two integration fixes 981e6ad262 + 76d4fdb759 (each its own commit, the int-p5b precedent) bring the tree back to exactly the documented baseline; my re-run at HEAD: Ran 3361 failures=5 errors=2 skipped=33, the set re-triaged above |
| 8 | The route-auth test must pass unchanged | done — serve/test_route_auth.py byte-identical to split-b's pin (git diff 33ce33a294..HEAD empty); my re-run: 8 OK |
| 9 | Remove task files from the tree | done — d82c1862df, six named-path git rm's |
| 10 | REPORT-int-p11a.md untracked | done as committed (ccf55e8e73) — the plan's "untracked" note is overridden by this run's instruction to write and commit the report; disclosed at REPORT-int-p11a.md:174-179 with the house precedent (int-p5b's report, split-a's D4, split-b's O3 — all committed the same way, all disclosed); the brief itself reviews the report as a tracked tree file, so the override is the only reading under which this review is possible |

No item is absent from the tree or left undone by the coder; the two judgement calls (the report's
tracking, split-a's N3 recorded-not-folded) are disclosed with house precedent and are the only
consistent readings given the task-file rule in the same plan.

## Observations for the manager (non-blocking)

- **O1** — test_repo_tidy's flagged set is now REPORT-int-p11a.md + docs/REVIEW-LINT.md, and will
  carry REVIEW-RESULT.md itself once this review is committed (the task-file regex matches the
  `REVIEW-`/`REPORT-` prefixes). The test was already in the documented failure set at the int-p5b
  baseline, so the suite's pass/fail state is unchanged; the flagged-list growth is the house
  pattern every review commit shares. The docs/REVIEW-LINT.md rename-vs-exempt call and the report
  tracking stay the manager's (REPORT-int-p11a.md:198-204).
- **O2** — the ZFS-mtime sha256 flake (tools/test_setup_ling.py) reproduced in my tools run again;
  the three files it hashes are 0-line diff vs base, environmental, as int-p5b judged; the
  `sha256_checked` trust model remains the carried product question.
- **O3** — the carried open questions stand as the report lists them: split-b's O1
  (make_loading_handler's second inline key check at serve/server.py:10950 — auth.check_key would
  serve it, follow-up scope), the plan-vs-ARCH-16 admin-row gap, the lazy reads' leaf homes,
  split-a's D1-D4, and int-p5b's list (reachable in history at 0befbe9e0d).

## GPU work owed to the manager

None added by this diff — both parts are CPU-only Python moves (no engine source, no C++, no
generated file, no card path; the one route that would reach nvidia-smi, /api/catalog, is pinned
keyless-401 only). int-p5b's list rides unchanged (REPORT-int-p5b.md, reachable in history at
0befbe9e0d): the merged tree's full CUDA build and HIP gfx906 build; the wire-3 paused/resumed/
bwait emission (kinds 71-73) with its CUDA+HIP builds and the frame mode's live end-to-end; the
rank key's landing on card + card-side rank behaviour under real load + card-side /metrics
(optional) + the migration's P5 exit items; the legacy driver owes nothing (its optional card-side
check listed). I ran no GPU code: no CUDA/HIP binary, no engine, no nvidia-smi; every run above
carried CUDA_VISIBLE_DEVICES empty.

Rules checked: none touched — plans/arch-next/SPEC-saguaro.md is absent from this worktree and the
diff changes no SPEC rule's subject (serve/-internal Python only, plus the two attribution-table
updates the moved reads own); the rules the content implements are the ones the branches' reviews
cite (the move-only rule, CFG-2's env ban, ARCH-16's split lines). review_lint OK.

REVIEW-RESULT.md the only file written and committed (named-path add); no code edited; no GPU, no
engine, no nvidia-smi; no path outside the worktree; no sub-agents; no questions asked; relative
paths only; no cd, no cd .., no git stash, no git add -A; no attribution lines.