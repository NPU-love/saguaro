# REPORT-attr-changelog-history.md - job A5 of the Maya attribution plan (run 12-18)

Base: int-p3d (`16db01c3af`), branch `saguaro/q1-attr-changelog-history`. One content commit
(`1da662568f`): the carried upstream changelog is out of `CHANGELOG.md`; the released Saguaro
entries stay byte for byte. Docs-only job: no code, no build input, no GPU anything.

## What changed

- **`CHANGELOG.md`: 2,216 lines deleted, 0 inserted.** The cut is the carried-history heading
  `## [UNRELEASED]` (was line 2250, unique in the file) to end of file (was line 4464), plus the
  blank line that preceded the heading - the upstream project's own v1.1.x-to-v1.0.x history, its
  86 `## v*` version headings and the "Support Project Maya: buymeacoffee" link (was line 4441)
  included. The file now ends at the last bullet of `### Saguaro 1.2.1`, with its trailing newline.
- **The kept prefix is byte-identical:** `git show 16db01c3af:CHANGELOG.md | head -2248 | cmp -
  <(head -2248 CHANGELOG.md)` passes - lines 1-2248 (the `## Saguaro` intro and every released
  entry, 1.3.10 down to 1.2.1, plus the intake records like "Upstream Project Maya v1.1.89 -
  v1.1.90 taken in") are untouched. Q1 / the job binding: "Leave our released Saguaro entries
  unchanged"; the optional light pass over released entries was therefore NOT done.
- **Scripted where mechanical:** `scratch/strip_carried_changelog.py` (scratch-only, not
  committed - the job's file set is `CHANGELOG.md` alone) locates the single `## [UNRELEASED]`
  heading, refuses if it is absent or not unique, takes the preceding blank line with it, and
  re-checks the post-state. `--check` mode: rc 1 before the run (heading present, 86 upstream
  headings remain), rc 0 after (no heading, no `## v<digits>` headings), and it is idempotent.

## Counts before / after

| | before (int-p3d) | after |
|---|---:|---:|
| `CHANGELOG.md` lines | 4,464 | 2,248 |
| lines matching `maya` (case-insensitive) | 355 | 99 |
| lines matching `maya\|peasant\|mw00\|buymeacoffee` in the deleted range | 256 | - |
| `buymeacoffee` mentions | 1 | 0 |
| upstream `## v*` version headings | 86 | 0 |
| `## [UNRELEASED]` headings | 1 | 0 |

The 256 and the ~99 match the reference plan's inventory figures exactly. The 99 remaining Maya
lines are all in the released Saguaro entries (the record of what shipped - Q1).

## What was left, and why

- **The 99 Maya lines in the released entries** (Q1, and this job's binding): the plan names the
  released entries as the record of what shipped; only the carried history goes.
- **The `## Saguaro` intro at :7-20** - the "a fork that unites Project Maya's engines" sentence,
  the "**Credits:** built on Project Maya ... Everything below the next section is upstream
  Project Maya history" bullet: **A1's file set** (`CHANGELOG.md :7-20 intro only`), and A5's
  collision rule is "the top-of-file hunks only: no overlap", so this run did not touch it. The
  "Everything below the next section..." sentence now dangles (the section is gone) until A1 lands;
  in the plan's order A1 runs before A5, so on the intended merge order this is transient. Open
  question 1 below.
- **`docs/release-notes-1.2.x.md`, `docs/design/`, the git history, the GitHub release pages:**
  outside A5's file set (reference plan (e): history stays; Q1 keeps the released pages as
  published).
- **`tools/calibrate_ds4_tp.py` / `tools/calibrate_mm3_prefill.py`** read `CHANGELOG.md` as a
  token corpus for calibration prompts (a slice of its first `n*6` characters, both long before
  line 2248): they still work, shorter corpus, no test named them; not touched.

## Checks done on the cut itself

- Prefix byte-identity: the `cmp` above. `git diff --stat`: 1 file changed, 2216 deletions(-).
- No file outside `CHANGELOG.md` changed (`git status` clean after the commit; the script and its
  logs live in `scratch/`, which the tree excludes).
- Nothing links into the deleted range: `grep -rn 'CHANGELOG\.md#'` over `docs/`, `README.md`,
  `NOTICE.md`, `serve/web/` finds no anchor links into it, so `test_docs_new_engines`'
  link check is safe.
- The speed figures `tools/test_docs_new_engines.py` pins in the CHANGELOG (`(about |~)(32|40|51)`,
  from `hy4_fit.MEASURED` / `ik2_fit.MEASURED`) all sit in the KEPT region (lines 139, 1029, 2174,
  2178, 2229, 2235) - verified by scanning every match and classifying it by line number before
  cutting.
- `serve/test_update.py:117` reads the CHANGELOG's top (`^### Saguaro X.Y.Z`) - kept region.
- No test, source or CMake file reads `CHANGELOG.md` at all: `grep -rln CHANGELOG` over `tests/`,
  `src/`, `include/`, `runtime/`, `engines/`, `cmake/`, `CMakeLists.txt` - empty.
- The suite's own verdicts (`test_docs_new_engines`, `serve.test_update`) are inside the green runs
  below.

## Tests run and their results (CPU only; `CUDA_VISIBLE_DEVICES=`, `TMPDIR=$PWD/scratch`, venv python; logs under `scratch/`)

The plan names the CPU suites at the documented pre-existing set (int-p3d's record); each run one
at a time, exactly the named modules:

- **serve suite:** `python -m unittest discover -s serve -p "test_*.py" -t .` - **2138 tests, 0
  failures, 0 errors, 24 skipped, rc 0** (913.4 s; `scratch/serve-suite.log`). Matches the
  documented int-p3d set exactly (2138 / 0F / 0E / 24S). The two load-flaky tests the int-p3d plan
  named did not fire (nothing to re-run).
- **tools suite:** `/opt/llm/saguaro/.venv/bin/python tools/run_tests.py` - **3188 tests, 3148 ok,
  33 skipped, 5 failed + 2 errors, rc 1 by design on the known set** (723.2 s;
  `scratch/tools-suite.log`). The 7 failures are the documented pre-existing set, name for name:
  - `test_glm_oracle` + `test_shards` (ERRORs - the documented importers of `ref/` sources that
    this worktree does not carry: `test_glm_oracle` fails on `from glm import Glm5Next`, ref/glm.py;
    this tree's `ref/` holds only this job's two attribution plan files);
  - `test_rename_upstream` x2 (`test_check_passes_over_the_worktree`,
    `test_internal_tool_check_passes_over_the_worktree` - the stale-name check);
  - `test_api_doc.test_no_unmapped_route_families` (documented pre-existing);
  - `test_repo_tidy.test_no_task_files_tracked` - the pre-existing category: it flags the 7
    tracked task names (`REPORT-int-14b/p3a/p3b/p3c/p3d.md`, `REVIEW-RESULT.md`,
    `docs/REVIEW-LINT.md`). This report's commit adds an eighth name - the same category, disclosed
    (open question 2).
  - `test_setup_ling.test_model_step_checks_the_sha256` - the documented ZFS-mtime flake, below.
- **The setup_ling flake, re-run in isolation** (the documented handling, int-p3c/p3d): first
  isolated run rc 1 with the same "SystemExit not raised", then rc 0, rc 0 - intermittent, the
  documented pattern (int-p3c saw it fail twice and go green on the third). Mechanism confirmed in
  the source: the sha cache at `saguaro.py:5278` keys on (size, `st_mtime_ns`), and the test's two
  same-size writes land inside one mtime tick on this filesystem, so the re-check is skipped and no
  `SystemExit` is raised. Unrelated to this job's diff (CHANGELOG.md only - the test never reads
  it). Unlike int-p3d's re-run, this one used **no `cd`**: the module self-locates via `__file__`
  (`tools/test_setup_ling.py` run directly from the root, `Steps.test_model_step_checks_the_sha256`).
- **ctest: NOT run - disclosed deviation.** The general job clause names ctest, but this diff is
  `CHANGELOG.md` alone: no CMake, src, include or test file changed, and nothing in `tests/`,
  `src/`, `include/`, `runtime/`, `engines/`, `cmake/` or `CMakeLists.txt` reads `CHANGELOG.md`
  (grep above), so a build would only re-verify the base. The ctest result carries from the base:
  **99/99 at int-p3d** on this exact tree apart from this markdown deletion. (The int-p3d report
  used the same carry-over logic for zero-delta suites.)
- **The four cheap checks** (`raw_alloc.py`, `check_env_ban.py`, `gen_tuning_table.py --check`,
  `gen_env_switch_table.py --check`): not run - not plan-named for this job and no Python source
  changed; disclosed.
- **The script's own `--check`:** rc 1 before the cut (heading + 86 upstream headings present), rc
  0 after (clean), idempotent on re-run.

## GPU work owed to the manager

**None from this job** - A5 is a markdown deletion; it names no GPU test, runs no engine, and
touches no build input. The standing card list from int-p3d (the CB2 batches per branch, the
p3-pregrow-wiring toolkit build, the real-backend worker run, the finisher's checklist, the
card-box serve suite) is unchanged by this commit. Nothing was run here that uses a GPU: no CUDA/HIP
test binary, no engine, no `nvidia-smi`.

## Files

- `CHANGELOG.md` - the only tree file changed (commit `1da662568f`, named-path add).
- `scratch/strip_carried_changelog.py`, `scratch/serve-suite.log`, `scratch/tools-suite.log`,
  `scratch/setup_ling_isolated.log`, `scratch/setup_ling_try{1,2,3}.log` - scratch, uncommitted.
- `REPORT-attr-changelog-history.md` - this report, committed with `git add -f` (it is on the
  shared exclude, line 1859 - the house way for the integration/attribution reports).

## Open questions for the manager

1. **The dangling intro sentence.** The `## Saguaro` intro (:7-20) still says "Everything below
   the next section is upstream Project Maya history" and carries the Credits bullet - both A1's
   file set, which A5's collision rule ("the top-of-file hunks only: no overlap") forbade this run
   from touching. Until A1 lands, that sentence points at the deleted section. The plan's order
   (A1 first, A5 fifth) means the intended merge order never shows the dangling state; if A5 lands
   before A1, A1's intro rewrite absorbs it. Say the word if you want the intro handled here
   instead (it would breach A5's file set as written).
2. **`test_repo_tidy`'s flagged list grows by one name** with this report's commit (the eighth:
   `REPORT-attr-changelog-history.md`) - the same pre-existing category as int-p3d's open question
   1 (int-p3a's stands). It stays a pre-existing failure either way.
3. **The optional light pass over the released entries was not done**, per the binding ("Leave our
   released Saguaro entries unchanged (Q1)"). The 99 Maya lines in them stay. If Ken ever wants the
   light pass, it is a separate job on the released sections only.

## Rules checked

- **No GPU anywhere:** no CUDA/HIP test binary, no engine, no `nvidia-smi`; the runs were
  CPU-only python suites. No build was needed or done (docs-only diff).
- **Worktree containment:** every read and write stayed inside this worktree; no `/tmp`, no
  `/opt/llm` (except the documented venv python
  `/opt/llm/saguaro/.venv/bin/python`), no other `/data/llm` folder. `ref/` was read for this
  job's own plan only. Relative paths only; no `cd`, no `cd ..`, no `git stash`, no `pkill -f` /
  `pgrep -f`.
- **Temp files and every log under `scratch/`**; the script lives in `scratch/` and is not
  committed (the job's file set is `CHANGELOG.md` alone).
- **Committed after each step; `git add` named paths only** - never `git add -A` (the report goes
  in with `-f`, on the shared exclude, the house way). No `Co-Authored-By`, `Claude-Session` or
  `Assisted-by` lines; no push.
- **`serve/qfn_engine.py` not touched** (no code change at all; the generator route was not needed).
- **No test weakened, skipped or edited** to reach a green: the 7 tools failures are the
  documented pre-existing set, reproduced name for name; the flake was re-run, not edited.
- **No sub-agents, no questions asked** (unattended run).