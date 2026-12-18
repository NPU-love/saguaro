# REPORT-int-p11a.md — int-p11a: merge the passed server-split parts A + B onto int-p5b

Base: `refs/heads/saguaro/q1-int-p5b` = `0befbe9e0d`. Branch: `saguaro/q1-int-p11a`.
Plan: PLAN-int-p11a.md (merge A, then B; read each REVIEW-RESULT.md and fold the nits as separate
commits; resolve the server.py conflicts keeping both moves; serve suite + tools suite; the
route-auth test must pass unchanged; remove task files from the tree).

## What merged, in the plan's order

1. **saguaro/q1-p11-server-split-a** (metrics + vision) — already merged when this run started:
   `17d312ecc1`, parents `0befbe9e0d` + `27e4f0dde1` (the branch's tip). Verified a real merge with
   the expected parents and not redone (no rewrite; the int-p5b review's "no rewrite" rule). That
   merge had already dropped the branch's FIX-REPORT.md and REPORT-p11-server-split-a.md from the
   tree; kept (the house agent-file rule, both reachable as ancestors).
2. **saguaro/q1-p11-server-split-b** (admin + auth, with the route-auth table test) — merged in
   `be11923de2`, parents `7e94956bc4` (this branch after the two split-a nit folds) + `33ce33a294`
   (the branch's tip).

### The conflicts and their resolution

- **serve/server.py** — one conflict region, the import block: HEAD carried split-a's `gpu_map`
  import plus its `from serve.gpu_map import nvml_pids` re-import line; split-b added `admin, auth`
  to the `from serve import ...` line. Resolved as the union — both lines kept, both moves intact.
  Verified mechanically, not by eye: the merged server.py's +/- line set against the pre-merge HEAD
  equals base-vs-split-b exactly, and against split-b equals base-vs-split-a exactly (the two moves
  touch disjoint regions: 656-/38+ and 301-/20+, and 693+319 = 1012 lines vs base, matching each
  branch's own diff stat); `serve/admin.py`, `serve/auth.py`, `serve/test_route_auth.py`
  byte-identical to split-b; `serve/metrics.py`, `serve/vision/`, `serve/gpu_map.py`,
  `serve/test_read_heartbeat.py` byte-identical to the pre-merge tree; the module imports clean
  (`import serve.server, serve.admin, serve.auth, serve.metrics, serve.vision.elastic`,
  CUDA_VISIBLE_DEVICES empty); every touched file py_compiles.
- **REVIEW-RESULT.md** — modify/modify (the tree held split-a's review, split-b carries its own).
  Resolved to split-b's, the tree's convention since the split-a merge (the tree carried the most
  recently merged branch's review), then it left the tree in the task-file step below; both reviews
  stay reachable as ancestors, and split-b's also sits in `scratch/int-p11a/review-split-b.md`.

The Service's thin delegators stay, per the plan: split-a's 25 metrics + 6 vision delegates and
split-b's admin/auth delegates (`return admin.X(self, ...) / auth.X(self, ...)` — the admin row at
serve/server.py:4794-4973, the auth door at :9257-9271, `_note_priority_cap` at :4480 in the merged
tree) are all present, verified by the byte-level diff checks above.

## The nits, folded (each its own commit)

**Split-a** (REVIEW-RESULT.md, the fix-pass verification, verdict MERGE-WITH-NITS):

- **N1** — serve/vision/elastic.py:32 trailing whitespace: dropped. `d616259433`.
- **N2** — serve/metrics.py:225 the moved `_turn_record` docstring said `self.service.turns` where
  the base said `self.turns`: restored to the base wording, so the moved text matches the base
  byte-for-byte again (the Service delegate keeps the base wording; no test pins the module's copy —
  grepped). `7e94956bc4`.
- **N3** — the branch REPORT attributed the prometheus() edits to two of the three p3 branches:
  **not foldable in the tree** — REPORT-p11-server-split-a.md had already left the tree at the
  split-a merge (and is excluded past the shared info/exclude); restoring it to fix one attribution
  line would fight the task-file rule. The correction is recorded here: **all three** p3 branches
  (p3-pause-engine, p3-mem-thread-pregrow, int-p3c) carry the identical prometheus() hunks. The
  review's conclusion is unaffected: prometheus() stays in serve/server.py, byte-unchanged vs base.

**Split-b** (REVIEW-RESULT.md, verdict MERGE-WITH-NITS):

- **N1** — the five stale comments naming the old homes: re-pointed to serve/admin.py in
  `4ee6806ad0` — serve/server.py:11893 (was :12512 at the branch's tip, `_restart_with()`),
  serve/models.py:626/838 (`server._save_context` -> serve/admin.py's `_save_context`),
  serve/test_dashboard.py:476/516 (the shared `_restart_with()`, `Service._restart_with`).
  Comment-only: no assertion, no code, no test behaviour touched; the review had judged them not
  worth a commit on the branch, the integration plan folds them.
- **N2** — the branch report's layering claim overstated what the lint shows: corrected in
  `3c823ae30d` (two places). tools/lint/layering.py reports edge *classes*, not per-file edges, and
  admin.py's config_names import lands in the pre-existing `server -> tools` class (serve/server.py
  already imported config_names at the base). Re-run here on the merged tree: warn-only, exit 0,
  7 edge classes, `server -> tools: 19` (`scratch/int-p11a/layering-merged.log`).
- **N3** (the flakes' once-rerun logs not saved in the branch's scratch) and **N4** (step 0 used
  two-dot history instead of the plan's literal three-dot diff) — process disclosures the review
  itself verified (the end state was green at the branch's HEAD with zero errors; the step-0
  conclusion spot-verified independently). Nothing in the tree to fold; carried here.

## The integration fixes (what the first tools-suite run found)

The first tools-suite run on the merged tree (`scratch/int-p11a/tools-suite.log`): **Ran 3361,
failures=8, errors=3, skipped=33** — four beyond the documented base set, all three real
cross-surface gaps of the two moves (neither branch ran the tools suite; each ran only the serve
suite, so these surface here for the first time — int-p5b's precedent is the shape: integration
fixes, each its own commit):

- `981e6ad262` — **tools/test_setup_qfn.py** (split-a's vision move): the test's fake Svc copies
  `Service._vision_up/_vision_lends` off the class, and since the move those are thin delegators
  into `self.vision_lifecycle` (serve/vision/elastic.py), which the fake did not carry:
  AttributeError, the suite's only new ERROR. The fix wires the fake to the real VisionLifecycle —
  the same seam Service.__init__ builds — so the test drives the same Service entry point into the
  same moved body; every assertion unchanged (the refusal's --vram-elastic wording, the started +
  vision_held facts), no test weakened. `tools.test_setup_qfn`: 219 OK skipped=1 after.
- `76d4fdb759` — **config/env_reads_allow.txt + tools/test_cfg7_completeness.py** (split-b's admin
  move): the moved reads' attributions follow serve/admin.py. The allowlist regenerated with its
  house tool (`tools/check_env_ban.py --write`, the reviewed diff: +serve/admin.py
  SAGUARO_MOCK_RELOAD_S and SAGUARO_RESTART_ON_UPDATE, -the stale serve/server.py
  SAGUARO_MOCK_RELOAD_S the tree no longer carries; 2266 pairs from 3119 read sites, check rc 0
  after — the lint's own rule: a read that moves is a read that gets reviewed; this is that review,
  bodies and sites unchanged). KEY_PINS gains serve/admin.py's two reads pinned exactly as
  server.py's and models.py's copies are (args -> X(ENGINE_ARGS), model_name -> X(IDENTITY)).
  `tools.test_check_env_ban` 11 OK, `tools.test_cfg7_completeness` 15 OK after; the gap script
  (`scratch/int-p11a/pin_gaps.py`, the test's own scan functions) shows auth.py/metrics.py/gpu_map.py
  clean, no flag or env gap.

The two documented load-flaky real-subprocess tests (the plan's `test_load_crash…crash_page`,
`test_starting…last_config`) are serve-suite tests and passed in-suite — the rerun-alone was not
owed. The api_doc failure is pre-existing, not made worse: the unmapped `POST /slots/` family sits
in the base's server.py too (base :10570, now :9670 — the line shift is the moves' doing, the route
set is unchanged by both branches).

## Task files

`d82c1862df` — the plan's "remove task files from the tree" step, named-path `git rm` of the six
tracked agent files: the base's four integration records (REPORT-int-14b.md, REPORT-int-14c.md,
REPORT-int-p5b.md, REPORT-p5-drop-line-protocol.md, tracked since before this wave), REVIEW-RESULT.md
(both branches' reviews stay reachable as ancestors) and REPORT-p11-server-split-b.md (the merge
brought it in, the N2 fold corrected it). The house shape: integration records live in history, the
product tree carries none (int-p6b's rule). What stays untracked as found: MERGE-STATUS.md and
.merge-rc (the scripted-merge leftovers, the O3 precedent), PLAN-int-p11a.md and opencode.json (past
the shared info/exclude).

## Tests (CPU-only, one module at a time; `/opt/llm/saguaro/.venv/bin/python`, `TMPDIR=$PWD/scratch`, `CUDA_VISIBLE_DEVICES=` empty on every run)

- **serve.test_route_auth — 8 OK** (`scratch/int-p11a/route-auth.log`), and the plan's "must pass
  unchanged" holds in the strong sense: the file was never touched by this run — 0-line diff against
  split-b's pin.
- **serve suite** (`unittest discover -s serve -p 'test_*.py' -t .`) — **Ran 2294, OK, skipped=24**,
  zero failures, zero errors (`scratch/int-p11a/serve-suite.log`, ~17.5 min), run at `3c823ae30d`
  (the merge + all four nit folds). 2294 = the int-p5b base's 2286 + the 8 route-auth tests. The
  three later commits touch no serve/ file (`git diff 3c823ae30d..HEAD -- serve/` empty — the two
  fixes are tools/ + config/, the removal deletes agent files), so the green carries to the final
  tree. The plan's two flaky subprocess tests passed in-suite; no rerun owed.
- **tools suite** (`unittest discover -s tools -p 'test_*.py'`) — first run **3361, failures=8,
  errors=3, skipped=33** (`scratch/int-p11a/tools-suite.log`); after the two integration fixes, the
  final run at `76d4fdb759`: **Ran 3361, failures=5, errors=2, skipped=33**
  (`scratch/int-p11a/tools-suite-final.log`) — **exactly the documented pre-existing set** int-p5b
  recorded, re-triaged: test_glm_oracle + test_shards (ERROR, `No module named 'glm'`/strata_pack
  imports — ref/ gitignored/absent, environmental), test_api_doc (the /slots/ family, pre-existing
  above), test_rename_upstream x2 (the rename residue, the exception-list fix left to the manager),
  test_repo_tidy (see below), test_setup_ling's sha256 (the documented ZFS-mtime flake —
  tools/test_setup_ling.py, setup.py and saguaro.py are 0-line diff vs base, so environmental, as
  int-p5b judged).
  - Note on the log: the `FAIL: the on arm's mean KL ...` line in both tools logs is the
    ds4_w4a8_kl tool's own verdict **stdout** inside tools/card_tests/test_ds4_w4a8_kl.py's
    synthetic-data test (which asserts the verdict's FAIL path over files under scratch/, no server);
    the unittest summaries (failures=5, errors=2) prove no such test failed. No card was touched.
- **Modules re-run alone after the fixes** (one at a time): tools.test_setup_qfn 219 OK skipped=1;
  tools.test_cfg7_completeness 15 OK; tools.test_check_env_ban 11 OK; tools.test_repo_tidy after the
  task-file removal: 1 flag, `docs/REVIEW-LINT.md` alone (`scratch/int-p11a/repo-tidy-after.log`) —
  see the open questions.
- **Lints and checks**: err_lint rc 0 clean (`scratch/int-p11a/err-lint.log`); layering warn-only
  rc 0, 7 edge classes (`scratch/int-p11a/layering-merged.log`); check_env_ban rc 0 after --write;
  py_compile of every touched file; the merged modules import clean.
- **serve/qfn_engine.py: 0-line diff vs base** — neither branch touched it and no integration commit
  did; engines/qfn/serve is absent, so the extract_qfn_engine.py rule never engaged (as int-p5b
  verified).

## GPU work owed to the manager (none run here — no GPU, no engine, no `nvidia-smi`)

Neither split adds GPU debt: both are CPU-only Python moves (no engine source, no C++, no generated
file), and the route-auth test adds no card path (the one route that would reach `nvidia-smi`,
/api/catalog, is pinned keyless-401 only, per split-b's review). int-p5b's list rides unchanged
(REPORT-int-p5b.md, reachable in history at `0befbe9e0d`):

- **The merged tree's full CUDA build and HIP gfx906 build** — owed since int-14b/int-14c, carrying
  the p5 branches' engine-side C++ (q1-p5-ranks' generate.cpp rank=N transport, controller.cpp
  split_by_rank, window_plan.hpp SCHED-6/8).
- **q1-p5-engine-client / q1-p5-drop-line-protocol:** the QFN engine's wire-3 paused/resumed/bwait
  emission (kinds 71-73) with its CUDA+HIP builds, and the frame mode's live end-to-end.
- **q1-p5-ranks:** the rank key's landing on card, the card-side rank behaviour under real load, the
  card-side /metrics end-to-end (optional), the migration's P5 exit items.
- **q1-p5-legacy-driver:** none owed by its plan; its report's optional card-side check listed.

## Deviations and disclosures

1. **The report is committed although PLAN-int-p11a says "REPORT-int-p11a.md untracked"** — this
   run's instruction says write and commit it; house precedent (REPORT-int-p5b and the branch
   reports before it, both disclosed the same override). Force-added past the shared info/exclude
   (line 1789). Consequence: tools.test_repo_tidy's regex flags this file too (the `REPORT-`
   prefix) alongside docs/REVIEW-LINT.md — the `git rm --cached` remedy is the manager's call
   (int-p8a disclosed the same shape).
2. **REVIEW-RESULT.md** resolved to split-b's review at the merge (the tree's convention since the
   split-a merge), then git rm'd in the task-file step — the product tree carries no agent file.
3. **The split-a merge was pre-existing** (the interrupted previous run's `17d312ecc1`): verified
   real with the expected parents, not redone, no rewrite; its drops of FIX-REPORT.md and
   REPORT-p11-server-split-a.md kept.
4. **Split-a's N3 is recorded, not folded** (the report file left the tree at the split-a merge —
   see above).
5. **Split-b's N3/N4 are carried, not folded** — process disclosures the review verified; nothing in
   the tree to change.
6. **The two integration fixes go beyond the plan's literal steps** — the plan requires the tools
   suite, and these were the only regressions standing between the merged tree and the documented
   baseline; int-p5b's three integration fixes are the precedent.
7. **MERGE-STATUS.md and .merge-rc left untracked as found** (the scripted-merge leftovers; the
   int-p9a/int-1312a O3 precedent); this report supersedes MERGE-STATUS.md's stale content.
8. **The tools suite's final full run was at `76d4fdb759`, before the task-file-removal commit** —
   the removal can only affect test_repo_tidy (the one test that reads `git ls-files`), which was
   re-run alone after it (1 flag: docs/REVIEW-LINT.md). No other tools test reads the removed files.

## Open questions for the manager

- **docs/REVIEW-LINT.md vs the task-file regex** — the contract doc tools/review_lint.py:23 links;
  the false positive int-14c/int-p5b left as a design call (rename the doc or exempt docs/) and
  int-p8a answered by renaming per that line's manager note. This plan's scope is task files, so it
  stays: test_repo_tidy's remaining flags are this doc + (per deviation 1) this report. The
  manager's policy call.
- **Split-a's D1-D4** (disclosed by its review, the manager's calls): D1 nvml_pids ->
  serve/gpu_map.py (verbatim, re-imported, needed to keep gpu_map.py self-contained); D2 the
  heartbeat source-pin retarget for read_states (same five assertions, the field's owner moved with
  metrics()); D3 the metrics move spans three commits (net diff move-only); D4 the branch report
  committed vs "untracked".
- **Split-b's O1-O3 and its report's OQs**: `make_loading_handler`'s own `_authorized`
  (serve/server.py:10950 in the merged tree — the second inline copy of the key check, outside the
  plan's make_handler scope; `auth.check_key` would serve it; left to the http.py split or a
  follow-up); the plan's admin list is narrower than ARCH-16's admin row (pulls,
  set_turbo/turbo_info, set_think_budget, set_priority_idle, report, telemetry stay for their part);
  the lazy reads (parse_allow / priority_idle_seconds / PRIORITY_NAMES stay serve/server.py's until
  a later part gives them a leaf home).
- **The ZFS-mtime flake** (test_setup_ling's sha256 test) failed again in both tools runs here —
  the code is 0-line diff vs base, so environmental, and the `sha256_checked` (size, mtime_ns)
  trust remains a product design call (int-p5b's open question, carried).
- **int-p5b's open questions ride unchanged** (ranks O1 prompt-read-slices, drop-line O2 spellings
  and N1 the C++ round trip, the legacy driver's unwired seam, p3-line-protocol's fate) —
  REPORT-int-p5b.md is reachable in history at `0befbe9e0d`.

## Rules checked

No GPU anywhere: no CUDA/HIP test binary, no engine build, no `nvidia-smi`, no generated file
regenerated — CPU-only Python, `CUDA_VISIBLE_DEVICES=` empty on every run, the plan's named suites
and modules one at a time. Worktree containment: nothing read, listed or written outside it;
relative paths only; no `cd`, no `cd ..`, no `git stash`, no `pkill -f`/`pgrep -f`; temp files and
logs under scratch/int-p11a/; no sub-agents; no questions asked. Named-path commits only, no
`git add -A`; no Co-Authored-By / Claude-Session / Assisted-by lines on any commit. serve/server.py
edited only through the merge's conflict resolution and the comment fold; serve/qfn_engine.py
untouched (0-line diff vs base). No test weakened: the route-auth pin byte-identical; the two
tools-test changes are a wiring fix and an attribution-table entry with every assertion unchanged;
the suite counts match the base's documented figures (serve 2286 -> 2294 = +8 route-auth; tools
3361 with exactly the documented failure set at the end). No SPEC file exists in this worktree or
in the diff (the brief's plans/arch-next/SPEC-saguaro.md is absent; the change is serve/-internal
Python only); the rules the content implements are the ones the branches' reviews cite (the move-only
rule, CFG-2's env ban, ARCH-16's split lines).