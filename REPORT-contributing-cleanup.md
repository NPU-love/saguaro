# REPORT - contributing-cleanup (2026-12-18)

Docs-only run on branch `saguaro/q1-contributing-cleanup` (base int-p3d, 16db01c3af). Per
PLAN-contributing-cleanup.md: rewrite CONTRIBUTING.md short and current. No code, no GPU.

## What changed

One file: **CONTRIBUTING.md** - rewritten, 69 lines -> 58 lines (commit 3534cd450c).

### The new outline

1. **A speed report or a new machine** - the test-report issue template link (the URL shape matches
   docs/TESTING.md's own link; the template is `.github/ISSUE_TEMPLATE/test-report.md`), `saguaro-report.txt`
   from `./saguaro.sh --report` (Windows `START-SAGUARO.bat --report`), `--bench` first so the report carries the
   speed results, and docs/TESTING.md for the whole round.
2. **A bug** - `--report` right after the failure, plus the engine log's end (the `.log` next to
   `saguaro-*.json` - the family saguaro.py actually writes, verified).
3. **A pull request** - base on `main`, one topic; new work targets `main` (the 1.4 line), `release/1.3.x` takes
   bug-fix PRs only (plan step 3; the branch exists: remotes/saguaro/release/1.3.x); measure before/after with
   numbers in the description; new settings are `SAGUARO_*` env vars with a docs/SETTINGS.md row (the old text
   said `SAGUARO_GLM_*` - docs/SETTINGS.md now says the settings are `SAGUARO_*` and the `MAYA_*`/`STRATA_*`
   spellings no longer count, so the text follows the doc); tests with the change, comments only where the code
   is not plain (plan step 1's style pointers); AMD (HIP) first class - an AMD build break is a regression, a new
   CUDA call needs its mapping in the HIP compatibility headers (`tools/check_hip_compat.py`,
   `tools/hip_syntax_check.py --rocm`).
4. **What the checks run** - verified against `.github/workflows/tests.yml` (plan step 1): the push/PR jobs are
   `python` (spec trace, AMD name mapping, Pascal-tier guards, raw-alloc lint, the three docs-vs-code checks,
   the C++ CPU tests, the server tests, the installer and tools tests) and `cpu-ctest` (CMake CPU build, ctest
   with the GPU hidden). The old text's three-item list was stale; the new list matches. The
   `qfn-hip-compile` job is `workflow_dispatch`-only (manual), so it is not listed as a per-push check.
   The file keeps the old text's promise the workflows' comments lean on: before merging, every target is
   built and the GPU tests run on the maintainers' cards.
5. **Supported platforms** - NVIDIA compute capability 6.0 (Pascal) and newer (the plan's "sm_60+"; per-model
   support varies and is pointed at docs/SETUP.md#what-you-need, whose main row is 7.0+ with a Pascal row);
   AMD RDNA 3/4 + halo APUs with ROCm 7, docs/AMD_SAGUARO.md, a break is a regression; Apple Silicon (Metal),
   docs/METAL.md; Windows, docs/WINDOWS.md.
6. **Licence** - MIT (LICENSE), contributors keep their copyright, no CLA (plan step 1).

### What was dropped

- The whole **"Upstream (Project Maya) intake"** section (plan step 2), with its engine-history notes
  (T8a/T8b, the Qwen path, the file list) - intake policy is internal and lives outside the repo; ref/UPSTREAM-SOURCES.md
  was read for context only and NOT copied into the repo.
- **Every Maya / Strata / upstream mention** (plan step 2): "Project Maya", "Maya engine", the `MAYA_USE_HIP`
  macro name and the `include/maya/hip_compat/` path (the HIP-compat rule is kept but pointed at the tools
  instead of the internal path), `docs/AMD_MAYA.md`-era names. Verified: `grep -inE
  "maya|strata|upstream|polystrata|basalt|T8a|T8b|<people>|D-0..|P0|P1|rc[0-9]" CONTRIBUTING.md` -> no matches.
- The old speed-report detail (the `glm fast:` / `glm split` / `glm stat:` / `glm spec:` log lines, the
  bench-method paragraph) - superseded by docs/TESTING.md and the template, per the plan's "keep the issue
  template link" and "keep it short".
- The "Areas where help is welcome" list and the Tesla V100 / RX 9070 XT specifics - not in the plan's section
  list; the merge-gate sentence covers the GPU testing.
- No LICENSE file was created or edited (plan step 2: the notices job is separate).

## Steps and their verification

- **Steps 1-3** are one coherent rewrite of the single file, so they went in one commit (3534cd450c); splitting
  one document edit into three commits would have produced empty or artificial commits. Step 2's cleanliness and
  step 3's 1.3.x/1.4 line are verified above and by the scripted check.
- **Step 4** (every path, command and file exists): scripted in `scratch/check_contributing.py`, output in
  `scratch/check_contributing.out` - **36 PASS, 0 FAIL, rc 0**. It checks: every repo path the text names
  (docs/TESTING.md, docs/SETTINGS.md, docs/SETUP.md + its `#what-you-need` anchor, docs/AMD_SAGUARO.md,
  docs/METAL.md, docs/WINDOWS.md, .github/workflows/tests.yml, tools/check_hip_compat.py,
  tools/hip_syntax_check.py, LICENSE, CHANGELOG.md, VERSION, saguaro.sh, START-SAGUARO.bat, the issue template);
  the user-side artifacts against saguaro.py (`saguaro-report.txt`, the `saguaro-<model>.json` family); the
  flags (`--report`, `--bench`, `--rocm`); the branches (`main`, `release/1.3.x`); the template URL shape; and
  that tests.yml really names every check the text lists. Nothing needed fixing or dropping. scratch/ is
  git-ignored by design, so the step produces no commit.
- **Step 5** (tests pinning CONTRIBUTING.md text): `grep -rn CONTRIBUTING tools/ serve/ tests/` -> **0 matches**
  (scratch/grep_contributing_pins.out). Only comments in `.github/workflows/tests.yml` (:2, :122) and
  `windows.yml` (:20) reference the file; both say the GPU tests run on the maintainers' cards before a merge,
  which the new text still promises - no update needed, so no commit for this step either.

## Tests run

The plan names no test modules (docs-only change). What ran, all CPU-only, no GPU, no engine:

- `python scratch/check_contributing.py` - the step-4 check above; rc 0, 36/36 PASS.
- `python tools/check_hip_compat.py` - ran over the whole tree as part of the check; rc 0 (this also confirms
  the tree's AMD mapping is clean at this commit).
- `python tools/hip_syntax_check.py --help` - rc 0, confirms the `--rocm` option the text names.

**GPU tests owed to the manager: none.** The change is documentation-only; no build, no engine, no card touched.
The pre-merge GPU gates (NVIDIA target builds, parity tests, the card-box serve suite) are unchanged by this
commit and remain the standing pre-merge practice the text describes.

## Open questions

1. The old "Areas where help is welcome" list (decode speed, Windows/NVIDIA, AMD, consumer GPUs, docs) was
   dropped for length - say if it should come back as one line.
2. The platform line says "compute capability 6.0 (Pascal) and newer" per the plan's "CUDA sm_60+", while
   docs/SETUP.md's main row reads "7.0 or newer" with Pascal as a per-model subset; the text points at that
   table for the per-model detail. If the intended wording is 7.0+, it is a one-line change.
3. `qfn-hip-compile` in tests.yml is manual-dispatch-only ("until Ken decides"); the checks list therefore
   covers only the per-push jobs. If it becomes automatic, the list needs its row.

## Commit

- 3534cd450c - CONTRIBUTING.md rewritten (the only tracked change; named-path add, no git add -A).
- This report is committed with a named-path `git add -f` (REPORT-*.md is on the .gitignore exclude line, the
  house way for the run reports). No Co-Authored-By / Claude-Session / Assisted-by lines.