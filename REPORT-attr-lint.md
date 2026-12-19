# REPORT-attr-lint.md - job A8 of the Maya attribution plan (attr-lint), run 12-18

Base int-p3d (16db01c3af). Job A8 per ref/PLAN-maya-attribution.md's job table and PLAN-attr-lint.md: the guard so
the credits do not creep back - **warn-only for now** (the fails come at P7's end), allowlist per the plan incl.
LICENSES/THIRD-PARTY and the quant ids. File set: `tools/test_attribution.py` only; collides-with: none; nothing
else touched.

## What changed

Two commits, both the job's own: `tools/test_attribution.py` (d51084311, the guard; 5a99304b5, the task-paper
allowlist from Q12 - see below) and this report (it quotes the patterns it documents, so it is allowlisted as a
task paper and does not inflate the count). No other file edited; **no content anywhere changed** - the lint only
guards the credits, it removes none.

The lint scans every tracked file (`git ls-files`, so the untracked scratch/ and ref/ papers are not the product;
351 binary files skipped the way git skips them, a NUL in the first 8 KB) and flags a line carrying, case-insensitively:

- `project maya` - the credit phrase (the hyphenated compat names - `~/.config/project-maya`, `project-maya` PR
  refs - deliberately do not match: they are on-disk names, not credits);
- `peasant[\s_-]*smith` - the name as person ("Peasant Smith") or as the HF owner ("peasantsmith"), **except** in
  the repo-id form `peasantsmith/...` (the download data - Q2/Q4);
- `mw00` - the GitHub handle (no exemption: the `github.com/mw00/project-maya` links and the `mw00 #570`-style
  comments are exactly what A1/A4 strip);
- `buymeacoffee` - the donation link (A1 deletes .github/FUNDING.yml).

Allowlist (the plan's, plus the two self-spelling cases the plan's own text calls for and Q12's task papers):

| allowed | why |
|---|---|
| `LICENSES/THIRD-PARTY` | the MIT floor - the one place the required copyright lines live (A1; the file does not exist in this worktree yet, the rule is forward-looking) |
| `peasantsmith/...` repo-id form, any file | the HF download data - the quants' published source (Q2/Q4) |
| CHANGELOG.md from its first `### Saguaro ` released entry on | released sections are history, left per (e)/Q1; the intro above the first entry stays guarded - A1's credits come out of exactly there |
| `docs/release-notes-*.md`, `docs/design/` | history and internal design records, left per (e) |
| `tools/saguaro/rename_*.py`, `tools/test_rename_upstream.py` | the rename tools and their test must spell the old names (c); A1 reworks their credits assertions |
| root-level `REPORT-*.md`, `REVIEW-RESULT.md`, `ROADMAP-*.md`, `DESIGN-*.md`, `INT-*-LIST.md` | Q12's task papers: not edited, not shipped, and the 1.4.0 import commit excludes every one - a guard that could never reach zero while the records quote the patterns they record would block the P7 enforce flip. Root-level only: a subdirectory `REPORT-x.md` still fails (pinned) |
| `tools/test_attribution.py` (self) | the lint spells the patterns it guards |

The quant ids Maya-L/M/S/XS/S24/S-v2 need no entry: no pattern matches them (Q2 - they stay as ids; only owner
prose trips the lint). Pinned as negative cases (`test_ids_and_compat_names_are_not`).

**The one judgment call beyond the job table's literal list** (disclosed): the task-paper row. The job table's
allowlist did not name the task papers; Q12 (binding, Ken 12-18) puts them outside the repo's future entirely (never
edited, excluded from the import), so flagging them is noise without guard value - and at the P7 enforce flip the
reported count had to be able to reach zero. The lint otherwise implements the job table's list exactly.

Mechanics: `ENFORCE = False` now - the tree test prints the report and passes; flipping the one flag at P7's end
turns the same scan into the failure (the plan: "A8 enforce at P7's end"). `python tools/test_attribution.py
--check` runs the scan and prints the summary standalone (rc 0 while warn-only). The tools suite discovers the
module automatically (`unittest discover -s tools -p "test_*.py"`, tools/run_tests.py) - no registration needed.
Non-git checkouts skip the tree test (the house pattern from test_rename_upstream's missing-tag skip).

## Counts before / after

Unit: (line, pattern) pairs - one count per pattern per line it appears on. A8 removes nothing, so the product
tree's counts are identical before and after; what changed is only that the guard now reports them and the
allowlist sorts them. (The pre-job scan read 321 pairs; 320 are product - the 321st was INT-136-LIST.md's one
`mw00` line, now task-paper-allowlisted.)

Final state of the whole tracked tree (scratch/attr_counts.out, the authoritative decomposition):

| bucket | pairs | what it is |
|---|---:|---|
| **reported by the lint (warn-only)** | **174** | the credit A1-A4 still owe, in 54 product files |
| `peasantsmith/...` repo-id form | 81 | download data (download.json files, LICENSE.ernie55's provenance line, test fixtures pinning download URLs) |
| CHANGELOG released sections | 49 | history (the released 1.3.x entries and the carried upstream history) |
| `docs/release-notes-*` | 10 | per-release history |
| rename tools + their test | 6 | must spell the old names |
| task papers (Q12) | 19 | INT-136-LIST.md 1 + this report's pattern quotes 18 |
| the lint module itself | 29 | self-allowlisted (verified: the count is stable with it tracked) |
| **total raw** | **368** | = 174 + 81 + 49 + 10 + 6 + 19 + 29 |

Product-only view: 320 raw pairs before = 320 after; 174 reported + 146 allowlisted (81 + 49 + 10 + 6).
Reported per pattern: `project maya` 113, `peasant smith`/`peasantsmith` 29, `mw00` 32, `buymeacoffee` 0 (the one
`buymeacoffee` line is in the CHANGELOG's upstream history - exempt; FUNDING.yml's `buy_me_a_coffee:` key is
caught by the other two patterns).

## What was left, and why

- **The 174 reported are A1-A4's remaining work, not leftovers of this job.** Biggest: saguaro.py 33 (A3),
  NOTICE.md 16 + README.md 16 + LICENSE 2 + CONTRIBUTING.md 1 + .github/FUNDING.yml 2 + CHANGELOG intro 4 (A1),
  docs/ 68 lines across 19 files (A2; A2b's SETTINGS/FEATURES/... waits for int-14e + int-1312c + int-p6c),
  bench/results/MAYA-*.md + PROGRESS.md + the glm-spec README 6 (A2), src/ + include/ provenance comments 7 (A4 -
  the `mw00/project-maya#644`-style refs become "(upstream PR #644)"), tools/ 18 + engines/qfn/tools/iq_pack.py 1
  (maya_quants.py, maya_quant/*, test_setup_*, the download jsons' owner prose, chat_template.jinja,
  gguf_fix_arch.py - A2/A3/A4/A6 by file). The full per-file list is in scratch/attr_counts.out.
- **One reported file is deliberately not A1-A4 work and will keep warning until the manager decides:**
  tools/test_repo_tidy.py:2 (a docstring describing ref/ as "upstream Project Maya's own reference code" - not a
  rename tool, so not allowlisted; an A4 comment pass or an allowlist call is Ken's). The task papers that used to
  be flagged (INT-136-LIST.md) are allowlisted per Q12 (above).
- docs/triage/, docs/MI50_VALIDATION.md, docs/QUANT-PLAN.md, docs/DGX_SPARK.md, docs/SPEEDS.md carry 1 line each:
  the A2/A2b file-set decision is the attribution plan's, not A8's; they are reported, listed above.

## Tests run, and results

CPU only, no GPU, no engine, no build (no code changed). One at a time, on the setup's venv python
(/opt/llm/saguaro/.venv/bin/python), from the checkout root:

- `python -m unittest tools.test_attribution -v` - **8 tests, OK** (three runs during the job: 7 tests OK pre-first-
  commit at 9.0 s, 7 tests OK post-first-commit at 26.9 s, 8 tests OK after the Q12 fix at 9.6 s - the tree scan
  reads 71 MB of tracked files; the variance is IO, the result identical: 174 violations, rc 0 warn-only). The 8:
  credits caught; quant ids and compat names not caught; allowed paths; task papers root-level-only; repo-id
  exemption; CHANGELOG released-sections-only; warn-only-mode pin; the tree scan.
- `python tools/test_attribution.py --check` - rc 0, same 174/54 summary.

Not run: the full ctest/serve/tools suites. The plan's A8 row names no suite beyond the job's own module, A8
touches no code any suite exercises (one new test file, nothing imports it), and the run brief allows only
plan-named modules. At integration the manager should re-run the tools suite (this module joins it by discovery and
adds ~10-30 s; the documented pre-existing set - glm_oracle+shards importers, rename_upstream x2, api_doc,
repo_tidy's list, setup_ling's flake - is unaffected: nothing else changed).

**GPU work owed to the manager: none.** The job changes no engine code and runs nothing on a card.

## Open questions (for the manager)

1. **The enforce flip.** At P7's end: A1-A4 landed, reported count 0 (or allowlisted), then `ENFORCE = True` + the
   `test_warn_only_until_P7` pin updated in the same commit. Until then every run prints the 174.
2. **The `peasant` pattern breadth.** The job table wrote `peasant smith` (spaced); I read the allowlist's
   `peasantsmith/...` entry as requiring the pattern to also match the HF owner form, so the pattern is
   `peasant[\s_-]*smith` with the repo-id exemption. This flags owner prose like "peasantsmith's Maya quants"
   (saguaro.py:3165, maya_quants.py:199) - which Q2/Q4 retire anyway - and was verified to flag nothing beyond the
   name family. If Ken wants the narrow spaced form only, it is one regex.
3. **The task-paper allowlist row** (disclosed above): confirm Q12's task papers should be allowlisted rather than
   left flagged-and-inert. If Ken prefers them flagged, delete the row and the pinning test; the count grows by 19.
4. **tools/test_repo_tidy.py:2** (above): allowlist, fold into A4, or leave warning.
5. **CHANGELOG intro guard.** The lint guards CHANGELOG.md up to the first `### Saguaro ` header (today :22); A1's
   neutral intro must keep the patterns out of lines 1-21 or they stay reported (4 today). If A5 ever removes the
   released sections, the exemption key moves with the first header - worth a glance when A5 lands.

## Process

Worktree-contained (relative paths only, the one venv python absolute); no GPU/CUDA/HIP/engine/nvidia-smi; temp
files under scratch/ (attr_counts.py, attr_counts.out - untracked); commits on named paths only (the report with
-f, the shared exclude line 1921 - the house way for the reports); no push; no attribution trailers; no sub-agents;
no questions asked; no cd/cd .., no git stash, no pkill -f/pgrep -f; ref/ and the other plans read but not
modified; serve/qfn_engine.py untouched (no generator run owed).