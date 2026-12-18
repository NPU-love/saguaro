# REPORT-int-p11b.md — int-p11b: merge server-split part C (serve/families/) onto int-p11a

Base: `refs/heads/saguaro/q1-int-p11a` = `8355faf279`. Branch: `saguaro/q1-int-p11b`.
Plan: PLAN-int-p11b.md (merge saguaro/q1-p11-server-split-c — passed review with nits; read its
REVIEW-RESULT.md and fold the nits as separate commits; keep Service's thin delegators; the template
byte-identity test must pass unchanged; serve + tools suites, the 2 Real* tests under investigation in
serve-child-exit-hang re-run alone if they are the only failures; remove task files; report).

## What merged

**saguaro/q1-p11-server-split-c** (the families split: serve/families/ out of serve/server.py, the
golden fixture, the byte-identity pin) — merged in `41b147d41c`, parents `8355faf279` (int-p11a, parts
A + B already in) + `5767d903aa` (the branch's tip, its MERGE-WITH-NITS review). Net vs base: 8 files,
+115672/-511 (the 115281-line `serve/fixtures/families_golden.json` is the bulk).

### The conflicts and their resolution (exactly two, both expected)

- **serve/server.py** — the import block, exactly the textual conflict split-c's own review predicted
  (its O5: part B edits the same `from serve import ...` line; resolved trivial, keep both sides).
  Resolved as the union: `families` joins the `from serve import admin, auth, ds4_vision, errors, ...`
  line (HEAD's admin/auth from part B kept in place), HEAD's `from serve.gpu_map import nvml_pids`
  re-import line kept where it was, and split-c's `from serve.families import qwen, qwen4` added
  beside them. Both moves intact, nothing dropped.
- **REVIEW-RESULT.md** — modify/modify (the tree held int-p11a's review, split-c carries its own).
  Resolved to split-c's, the tree's convention since the split-a merge (the tree carried the most
  recently merged branch's review), then it left the tree in the task-file step below; both reviews
  stay reachable as ancestors (`8355faf279`, `5767d903aa`), and split-c's also sits in
  `scratch/split-c-REVIEW-RESULT.md`.

The Service's thin delegators stay, per the plan: the nine moved methods are one-line `return`
delegates into serve/families/ — `_qwen4_ids` serve/server.py:4509, `render_ids` :4512, `chat_prompt`
:6330, `tokenize` :6333, `detokenize` :6336, `count_tokens` :6339, `_closed_as_rendered` :6521,
`_opens_thinking` :6595, `_collapse` :6598.

Move fidelity checked mechanically, not by eye: `serve/families/__init__.py`, `serve/families/qwen.py`,
`serve/families/qwen4.py`, `serve/test_families.py` and `serve/fixtures/families_golden.json` are
byte-identical to the split-c branch (the one deliberate delta is the N1 newline fold below); every
file split-c did not touch is byte-identical to the base `8355faf279`; `serve/qfn_engine.py` is a
0-line diff vs the `0befbe9e0d` base and `engines/qfn/serve/` + `tools/saguaro/extract_qfn_engine.py`
are absent from this tree, so the extract rule never engaged (as int-p11a verified).

## The nits, folded (each its own commit)

Split-c's review (REVIEW-RESULT.md at `5767d903aa`, verdict MERGE-WITH-NITS) — all three folded:

- **N1** — serve/families/__init__.py's missing trailing newline: restored (`printf '\n' >>`; the file
  ended at opens_thinking's return `)` with no \n, the one byte in the move's diff that was not part
  of a verbatim move — the serve/server.py body it moved out of carries its newline, and the siblings
  qwen.py/qwen4.py and serve/server.py all end with one). Cosmetic only: the diff vs the branch is
  that single byte, no assertion, no code path, no test behaviour; the module still compiles.
  `1b7f7dd4ca`.
- **N2** — the branch report's step-0 hunk counts (48/48/48/17/10) named for their diff context: the
  note records they are at git's default three-line context, the zero-context (-U0) recount
  (56/56/56/36/14, p5-conv-identity none under both), and that the method-level conclusion is
  identical under either (only prepare, three hunks, in the p3 lineage). Verified on this tree before
  folding. `fb804ce0a5`.
- **N3** — the branch report's two part A/B pattern citations resolved on the integrated tree: the
  review could not check them on split-c (its tree forked at int-p5b before A/B merged); both check
  out here — serve/auth.py:64's lazy `from serve.server import PRIORITY_NAMES` (the same
  cycle-breaking lazy shape as serve/families/__init__.py:91's lazy `from serve.server import
  ENGINE_VISION` that count_tokens' moved body keeps) and serve/vision/elastic.py:12's
  `VisionLifecycle`. Verified in-tree before folding. `e8c70b275a`.

No integration fixes were owed: the tools-suite failure set below is the documented baseline plus
three confirmed load flakes — nothing attributable to this merge, and the merge-sensitive tools
modules (tools.test_setup_qfn, tools.test_cfg7_completeness, tools.test_check_env_ban) all passed in
suite. serve/families/ carries no env/config reads, so config/env_reads_allow.txt and cfg7's
KEY_PINS owed no change (check_env_ban rc 0, the same 3119 reads / 2266 pairs as int-p11a).

## Task files

`1df5c53dcf` — the plan's "Remove task files" step, named-path `git rm` of the three tracked agent
files: the base's integration record REPORT-int-p11a.md (superseded by this report), REVIEW-RESULT.md
(split-c's review, the tree's copy; all three nits folded before the removal; the review stays
reachable as ancestor `5767d903aa`) and REPORT-p11-server-split-c.md (the merge brought it in, the
N2/N3 folds corrected it). The house shape: integration records live in history, the product tree
carries none (int-p6b's rule; int-p11a's `d82c1862df` dropped its wave's branch records the same
way). What stays untracked as found: MERGE-STATUS.md and .merge-rc (the scripted-merge leftovers,
the O3 precedent), PLAN-int-p11b.md and opencode.json (past the shared info/exclude).
docs/REVIEW-LINT.md is NOT a task file — the review-lint contract doc tools/review_lint.py:23 links,
the one file the task-file regex still flags (a false positive since int-14c; the rename-vs-exempt
call stays the manager's, see open questions).

## Tests (CPU-only, one module at a time; `/opt/llm/saguaro/.venv/bin/python`, `TMPDIR=scratch`, `CUDA_VISIBLE_DEVICES=` empty on every run)

- **serve.test_families — 1 OK** (`scratch/int-p11b/test_families.log`): the plan's "the template
  byte-identity test must pass unchanged" holds in the strong sense — the test file and the fixture
  are byte-identical to split-c's, and the pin passes against the merged tree unmodified.
- **serve suite** (`unittest discover -s serve -p 'test_*.py' -t .`, verbose) — **Ran 2295 in
  1161.637s, OK, skipped=24**, zero failures, zero errors
  (`scratch/int-p11b/serve-suite-v.log`), run at `e8c70b275a` (the merge + all three nit folds).
  2295 = int-p11a's 2294 + the 1 families pin. **The plan's serve-child-exit-hang investigation is
  moot here: both Real* classes passed in-suite** — serve.test_load_crash.RealCrash (2 tests) and
  serve.test_starting.RealStart (6 tests), all `ok` — so the re-run-alone was not owed. Everything
  since the run touches no serve/ file (`git diff e8c70b275a..HEAD -- serve/` empty), so the green
  carries to the final tree. Note on the logs: a first non-verbose attempt hit the command's timeout
  mid-suite (`scratch/int-p11b/serve-suite.log`, 2082 lines, no summary — killed by the harness, not
  a test result) and was re-run verbose with a long timeout; same tree, no test changed between the
  two attempts.
- **tools suite** (`unittest discover -s tools -p 'test_*.py'`, verbose) — **Ran 3361 in 787.457s,
  failures=8, errors=2, skipped=33** (`scratch/int-p11b/tools-suite-v.log`), at the same `e8c70b275a`.
  Full triage, no merge regression in any bucket:
  - **The documented baseline 5F** (all present at int-p11a/int-p5b): test_api_doc's
    test_no_unmapped_route_families (the unmapped `POST /slots/` family — the route sits identically
    at the base serve/server.py:9670 and HEAD :9554, the line shift is the moves' doing, `docs/` is a
    0-line diff vs base); test_rename_upstream's two RealTree checks (the rename residue, the
    exception-list fix left to the manager); test_repo_tidy's test_no_task_files_tracked (the task
    files were present during the run — expected; see the re-run below); test_setup_ling's
    test_model_step_checks_the_sha256 (the documented ZFS-mtime environmental flake — the named files
    are 0-line diff vs base).
  - **3 confirmed load flakes, all pass when re-run alone** despite a machine at load ~19:
    test_p40_sweep_disk's test_ctrl_c_trap_removes_every_session_folder (1 test OK alone, rc 0) and
    test_setup_tui's test_ctrl_c_twice_stops_the_setup_and_the_running_command +
    test_maya_runs_on_the_screen_after_the_setup_and_ctrl_c_stops_it_as_without_it (2 tests OK in
    6.157s alone, rc 0). int-1312a documented these same three as non-reproducing load flakes; the
    conditions here (load ~19-23 on 40 cores, sibling worktrees running their own suites) match.
  - **The baseline 2E** (loader errors, files pre-existing at `8355faf279`, untouched —
    `git diff --name-only 8355faf279 HEAD -- tools/` is empty): test_glm_oracle (`No module named
    'glm'`) and test_shards (`No module named 'load'`).
  - Note on the log: the `FAIL: the on arm's mean KL ...` line is the ds4_w4a8_kl tool's own verdict
    **stdout** inside tools/card_tests/test_ds4_w4a8_kl.py's synthetic-data test (which asserts the
    verdict's FAIL path over files under scratch/, no server); the unittest summaries (failures=8,
    errors=2) account for every listed test and no such test failed. No card was touched. (The
    int-p11a report's note, carried.)
- **tools.test_repo_tidy re-run alone after the task-file removal and this report's commit**: the
  flagged set is `docs/REVIEW-LINT.md` + this report (`scratch/int-p11b/repo-tidy-after.log`) — the
  two documented flags, both the manager's calls (open questions). No other tools test reads the
  removed files (the removal deletes only agent files no test imports).
- **Lints and checks**: err_lint rc 0 clean (every error answer in serve/ built in serve/errors.py;
  `scratch/int-p11b/err_lint.log`); layering warn-only rc 0, 7 edge classes / 107 sites
  (`scratch/int-p11b/layering.log`) — `kernels -> families: 1` is the pre-existing C++ edge,
  `server -> tools: 19` pre-dates this wave; check_env_ban rc 0, 3119 reads all in the allowlist
  (2266 pairs), identical to int-p11a (`scratch/int-p11b/check_env_ban.log`).

## GPU work owed to the manager (none run here — no GPU, no engine, no `nvidia-smi`)

None from this diff: split-c is a CPU-only Python move (no engine source, no C++, no generated
file, no card path), and the families pin drives no server. int-p5b's list rides unchanged
(REPORT-int-p5b.md, reachable in history at `0befbe9e0d`; int-p11a carried the same list):

- **The merged tree's full CUDA build and HIP gfx906 build** — owed since int-14b/int-14c, carrying
  the p5 branches' engine-side C++ (q1-p5-ranks' generate.cpp rank=N transport, controller.cpp
  split_by_rank, window_plan.hpp SCHED-6/8).
- **q1-p5-engine-client / q1-p5-drop-line-protocol:** the QFN engine's wire-3 paused/resumed/bwait
  emission (kinds 71-73) with its CUDA+HIP builds, and the frame mode's live end-to-end.
- **q1-p5-ranks:** the rank key's landing on card, the card-side rank behaviour under real load, the
  card-side /metrics end-to-end (optional), the migration's P5 exit items.
- **q1-p5-legacy-driver:** none owed by its plan; its report's optional card-side check listed.

## Deviations and disclosures

1. **The report is committed although PLAN-int-p11b says "REPORT-int-p11b.md untracked"** — this
   run's instruction says write and commit it; house precedent (every prior wave disclosed the same
   override: split-c's own report's O1, int-p11a's deviation 1, int-p5b before it). Force-added past
   the shared info/exclude (line 1803 names it). Consequence: tools.test_repo_tidy's regex flags
   this file too (the `REPORT-` prefix) alongside docs/REVIEW-LINT.md — the `git rm --cached` remedy
   is the manager's call.
2. **REVIEW-RESULT.md** resolved to split-c's review at the merge (the tree's convention since the
   split-a merge), then git rm'd in the task-file step — the product tree carries no agent file.
3. **MERGE-STATUS.md and .merge-rc left untracked as found** (the scripted-merge leftovers; the
   int-p9a/int-1312a/int-p11a O3 precedent); this report supersedes MERGE-STATUS.md's stale content.
4. **The first serve-suite attempt was killed by the command harness's timeout mid-run**, not by a
   test failure; the verbose re-run on the same tree completed (disclosed above; both logs kept).
5. **Heavy machine load during the suites** (load ~19-23 on 40 cores; sibling worktrees running
   their own serve/tools suites and a live GPU server on port 5812) — the cause of the 3 confirmed
   flakes; each was re-run alone and passed, and none is in the documented baseline's place.
6. **No self-review of this wave was written** (unlike int-p11a's `8355faf279`, which carries a
   local-agent review of the wave): this plan scopes merge + folds + suites + task files + report,
   and no review pass was requested or run here. If the manager wants a REVIEW-RESULT.md for
   int-p11b, it is a separate pass over `git diff 0befbe9e0d..HEAD`.

## Open questions for the manager

- **docs/REVIEW-LINT.md vs the task-file regex** — the contract doc tools/review_lint.py:23 links;
  the false positive int-14c/int-p5b/int-p11a left as a design call (rename the doc or exempt
  docs/) and int-p8a answered by renaming per that line's manager note. This plan's scope is task
  files, so it stays: test_repo_tidy's remaining flags are this doc + (per deviation 1) this report.
  The manager's policy call.
- **Split-c's carried questions**: O3 prepare's future — prepare stays because the p3 lineage edits
  it; when those branches land (or are dropped), prepare is the next families move (its three edit
  sites are the vision-encode lines and the overrun check, all of which would move with it). O4 the
  golden fixture's 1.4 MB size (the byte tokenizer's id lists; the sha256-instead option kept in
  reserve, plain JSON kept so a diff reads as a diff). Its O5 (the A+B+C import-line conflict)
  materialized exactly as predicted and is closed here (the union, above).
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
  a later part gives them a leaf home — note serve/families/__init__.py:91's lazy ENGINE_VISION read
  is the same shape, now in a families home).
- **The ZFS-mtime flake** (test_setup_ling's sha256 test) failed again in the tools run here —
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
logs under scratch/int-p11b/; no sub-agents; no questions asked. Named-path commits only, no
`git add -A`; no Co-Authored-By / Claude-Session / Assisted-by lines on any commit. serve/server.py
edited only through the merge's conflict resolution; serve/qfn_engine.py untouched (0-line diff vs
base) and the extract rule never engaged (engines/qfn/serve absent). No test weakened: the families
pin byte-identical to the branch and passing unmodified; no tools test touched (the merge changed no
tools/ file); the suite counts match the base's documented figures (serve 2294 -> 2295 = +1 families
pin; tools 3361 with the documented baseline set plus the three confirmed load flakes). No SPEC file
exists in this worktree or in the diff (the brief's plans/arch-next/SPEC-saguaro.md is absent; the
change is serve/-internal Python only); the rules the content implements are the ones the branches'
reviews cite (the move-only rule, CFG-2's env ban, ARCH-16's serve/families/ line).