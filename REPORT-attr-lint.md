# REPORT-attr-lint.md - job A8 of the Maya attribution plan (attr-lint), run 12-18

Base int-p3d (16db01c3af). Job A8 per ref/PLAN-maya-attribution.md's job table and PLAN-attr-lint.md: the guard so
the credits do not creep back - **warn-only for now** (the fails come at P7's end), allowlist per the plan incl.
LICENSES/THIRD-PARTY and the quant ids. File set: `tools/test_attribution.py` only; collides-with: none; nothing
else touched.

## What changed

One new file, `tools/test_attribution.py` (187 lines, commit d51084311). No other file edited; no content anywhere
changed, so the tree's credit counts are the same before and after the job - the lint only guards them.

The lint scans every tracked file (`git ls-files`, so the untracked scratch/ and ref/ papers are not the product;
351 binary files skipped the way git skips them, a NUL in the first 8 KB) and flags a line carrying, case-insensitively:

- `project maya` - the credit phrase (the hyphenated compat names - `~/.config/project-maya`, `project-maya` PR
  refs - do not match, and must not: they are on-disk names);
- `peasant[\s_-]*smith` - the name as person ("Peasant Smith") or as the HF owner ("peasantsmith"), **except** in
  the repo-id form `peasantsmith/...` (the download data - Q2/Q4);
- `mw00` - the GitHub handle (no exemption: the `github.com/mw00/project-maya` links and the `mw00 #570`-style
  comments are exactly what A1/A4 strip);
- `buymeacoffee` - the donation link (A1 deletes .github/FUNDING.yml).

Allowlist (the plan's, plus the two self-spelling cases the plan's own text calls for - the rename tools "must spell
the old names" (c), and a lint must spell the patterns it guards):

| allowed | why |
|---|---|
| `LICENSES/THIRD-PARTY` | the MIT floor - the one place the required copyright lines live (A1; the file does not exist in this worktree yet, the rule is forward-looking) |
| `peasantsmith/...` repo-id form, any file | the HF download data - the quants' published source (Q2/Q4) |
| CHANGELOG.md from its first `### Saguaro ` released entry on | released sections are history, left per (e)/Q1; the intro above the first entry stays guarded - A1's credits come out of exactly there |
| `docs/release-notes-*.md`, `docs/design/` | history and internal design records, left per (e) |
| `tools/saguaro/rename_*.py`, `tools/test_rename_upstream.py` | the rename tools and their test must spell the old names (c); A1 reworks their credits assertions |
| `tools/test_attribution.py` (self) | the lint spells the patterns it guards |

The quant ids Maya-L/M/S/XS/S24/S-v2 need no entry: no pattern matches them (Q2 - they stay as ids; only owner
prose trips the lint). Pinned as negative cases (`test_ids_and_compat_names_are_not`).

Mechanics: `ENFORCE = False` now - the tree test prints the report and passes; flipping the one flag at P7's end
turns the same scan into the failure (the plan: "A8 enforce at P7's end"). `python tools/test_attribution.py
--check` runs the scan and prints the summary standalone (rc 0 while warn-only). The tools suite discovers the
module automatically (`unittest discover -s tools -p "test_*.py"`, tools/run_tests.py) - no registration needed.
Non-git checkouts skip the tree test (the house pattern from test_rename_upstream's missing-tag skip).

## Counts before / after

Unit: (line, pattern) pairs over the tracked text tree - one count per pattern per line it appears on.

| | before | after |
|---|---:|---:|
| `project maya` | 173 | 173 |
| `peasant smith` / `peasantsmith` | 113 | 113 |
| `mw00` | 34 | 34 |
| `buymeacoffee` | 1 | 1 |
| **total** | **321** | **321** |

Unchanged because A8 removes nothing - it is the guard. The lint's decomposition of the 321 (scratch/attr_counts.out):

| bucket | count | what it is |
|---|---:|---|
| **reported (warn-only)** | **175** | the credit A1-A4 still owe, in 55 files |
| `peasantsmith/...` repo-id form | 81 | download data (download.json files, LICENSE.ernie55's provenance line, test fixtures pinning download URLs) |
| CHANGELOG released sections | 49 | history (the released 1.3.x entries and the carried upstream history) |
| `docs/release-notes-*` | 10 | per-release history |
| rename tools + their test | 6 | must spell the old names |
| `LICENSES/THIRD-PARTY`, `docs/design/` | 0 | file absent until A1; no design doc carries the patterns today |

The lint file's own 19 pattern lines (docstring + test fixtures) are self-allowlisted - verified: the reported count
stays 175 after the lint file became tracked.

## What was left, and why

- **The 175 reported are A1-A4's remaining work, not leftovers of this job.** Biggest: saguaro.py 33 (A3),
  NOTICE.md 16 + README.md 16 + LICENSE 2 + CONTRIBUTING.md 1 + .github/FUNDING.yml 2 + CHANGELOG intro 4 (A1),
  docs/ 68 lines across 19 files (A2; A2b's SETTINGS/FEATURES/... waits for int-14e + int-1312c + int-p6c),
  bench/results/MAYA-*.md + PROGRESS.md + the glm-spec README 6 (A2), src/ + include/ provenance comments 7 (A4 -
  the `mw00/project-maya#644`-style refs become "(upstream PR #644)"), tools/ 18 + engines/qfn/tools/iq_pack.py 1
  (maya_quants.py, maya_quant/*, test_setup_*, the download jsons' owner prose, chat_template.jinja,
  gguf_fix_arch.py - A2/A3/A4/A6 by file). The per-file list is in scratch/attr_counts.out.
- **Two reported files are deliberately not A1-A4 work and will keep warning until the manager decides:**
  INT-136-LIST.md (a task paper - Q12: task papers are not edited and the 1.4.0 import excludes them, so the warning
  is inert) and tools/test_repo_tidy.py:2 (a docstring describing ref/ as "upstream Project Maya's own reference
  code" - not a rename tool, so not allowlisted; an A4 comment pass or an allowlist call is Ken's).
- docs/triage/, docs/MI50_VALIDATION.md, docs/QUANT-PLAN.md, docs/DGX_SPARK.md, docs/SPEEDS.md carry 1 line each:
  the A2/A2b file-set decision is the attribution plan's, not A8's; they are reported, listed above.

## Tests run, and results

CPU only, no GPU, no engine, no build (no code changed). One at a time, on the setup's venv python
(/opt/llm/saguaro/.venv/bin/python), from the checkout root:

- `python -m unittest tools.test_attribution -v` - **7 tests, OK** (ran twice: pre-commit 8.9 s, post-commit
  26.9 s - the tree scan reads 71 MB of tracked files; the variance is IO, the result identical: 175 violations,
  rc 0 warn-only). The 7: the four pattern/allowlist mechanism classes (credits caught; quant ids and compat names
  not caught; allowed paths; repo-id exemption; CHANGELOG released-sections-only) + warn-only-mode pin + the tree
  scan.
- `python tools/test_attribution.py --check` - rc 0, same 175/55 summary.

Not run: the full ctest/serve/tools suites. The plan's A8 row names no suite beyond the job's own module, A8
touches no code any suite exercises (one new test file, nothing imports it), and the run brief allows only
plan-named modules. At integration the manager should re-run the tools suite (this module joins it by discovery and
adds ~10-30 s; the documented pre-existing set - glm_oracle+shards importers, rename_upstream x2, api_doc,
repo_tidy's list, setup_ling's flake - is unaffected: nothing else changed).

**GPU work owed to the manager: none.** The job changes no engine code and runs nothing on a card.

## Open questions (for the manager)

1. **The enforce flip.** At P7's end: A1-A4 landed, reported count 0 (or allowlisted), then `ENFORCE = True` + the
   `test_warn_only_until_P7` pin updated in the same commit. Until then every run prints the 175.
2. **The `peasant` pattern breadth.** The job table wrote `peasant smith` (spaced); I read the allowlist's
   `peasantsmith/...` entry as requiring the pattern to also match the HF owner form, so the pattern is
   `peasant[\s_-]*smith` with the repo-id exemption. This flags owner prose like "peasantsmith's Maya quants"
   (saguaro.py:3165, maya_quants.py:199) - which Q2/Q4 retire anyway - and was verified to flag nothing beyond the
   name family. If Ken wants the narrow spaced form only, it is one regex.
3. **INT-136-LIST.md / tools/test_repo_tidy.py** (above): leave flagged-and-inert, allowlist, or fold into A4 -
   Ken's call; both are warn-only noise meanwhile.
4. **CHANGELOG intro guard.** The lint guards CHANGELOG.md up to the first `### Saguaro ` header (today :22); A1's
   neutral intro must keep the patterns out of lines 1-21 or they stay reported (4 today). If A5 ever removes the
   released sections, the exemption key moves with the first header - worth a glance when A5 lands.

## Process

Worktree-contained (relative paths only, the one venv python absolute); no GPU/CUDA/HIP/engine/nvidia-smi; temp
files under scratch/ (attr_counts.py, attr_counts.out - untracked); two commits, named paths only
(`git add tools/test_attribution.py`; the report with -f, the shared exclude line 1921 - the house way for the
reports); no push; no attribution trailers; no sub-agents; no questions asked; no cd/cd .., no git stash, no
pkill -f/pgrep -f; ref/ and the other plans read but not modified; serve/qfn_engine.py untouched (no generator
run owed).