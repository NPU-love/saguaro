# REPORT-attr-notices.md — job A1 of the Maya attribution plan

Role: coder · Base: int-p3d (`saguaro/q1-int-p3d` @ `16db01c3af`) · Branch: `saguaro/q1-attr-notices` ·
Change commit: `866cccd45d` (not pushed) · Date: 2026-12-18 · CPU-only (no GPU, no engine, no build).

## What the job is

Job A1 of the Maya attribution plan — `ref/PLAN-maya-attribution.md`'s "A1 brief" (the commit that strips the
attribution), executed under the binding points in `PLAN-attr-notices.md` with Ken's Q1–Q8 answers in
`ref/DECISIONS-ken-maya-attribution.md`. A1 rewrites the root LICENSE to Saguaro's own, moves the two upstream
copyright notices into a new `LICENSES/THIRD-PARTY`, strips the Maya credits from the user-facing docs, deletes the
funding/badge machinery, and retires the rename tool's credit pin. No code/engine change, so no build.

## What changed — commit `866cccd45d`, 12 files, +110 / −201

```
0	2	.github/FUNDING.yml            (deleted)
0	68	.github/scripts/hf_badges.py   (deleted)
0	39	.github/workflows/badges.yml   (deleted)
3	12	CHANGELOG.md                  (intro neutralised; released history untouched)
3	2	LICENSE                       (root, rewritten)
24	0	LICENSES/THIRD-PARTY          (new)
0	50	NOTICE.md                     (Maya header + Maya-PR entries out)
7	21	README.md                     (built-on / quant-owner prose out)
3	3	tools/saguaro/rename_rules.py  (BRAND_RULES credit pin removed)
62	0	tools/test_attribution.py      (new — A8 lint, warn-only)
1	0	tools/test_docs_new_engines.py (NOTICE.md credit-free pin)
7	4	tools/test_rename_upstream.py  (credits test -> versions/quants test)
```

### 1. `LICENSES/THIRD-PARTY` (new, 24 lines) — brief step 1

One block, exactly as specified: the neutral lead-in `Portions of this software are derived from software
distributed under the following notice:`, blank, `MIT License`, blank, the **Strata** copyright (`:5`), then the
**Maya** copyright (`:6`), blank, then today's LICENSE lines 6–22 (the permission + warranty text) byte for byte.
The two copyright strings are exactly today's lines 3–4 (string match); the order is **Strata-first** per the
brief's block and step 4's "Strata comes first … never the reverse" (today's LICENSE carries Maya on `:3`, Strata
on `:4`; THIRD-PARTY reverses to Strata-first). No second copy of Strata's notice.

### 2. Root `LICENSE` (rewritten, 23 lines) — brief step 2

`MIT License` / blank / `Copyright (c) 2026 Ken Sanislo and the Saguaro contributors` / blank / the standard MIT
permission + disclaimer (copied from today's file, cmp-verified identical to old lines 6–22) / blank /
`Portions of this software are covered by third-party notices in LICENSES/THIRD-PARTY.`

### 3. Untouched LICENSE files — brief step 3

`engines/qfn/LICENSE` and every model-weight `LICENSE.*` (deepseek-v41, ernie55, hy4-flash, minimax-m31, qwen4,
qwen-community-1.0) are unchanged from base — `git diff --name-only saguaro/q1-int-p3d -- LICENSE* engines/qfn/LICENSE`
lists only the root `LICENSE`.

### 4. Credits out of the docs — brief step 4

- **NOTICE.md** (480 → 430, −50): dropped the Maya fork intro + Credits paragraph (kept the `# Saguaro` title and the
  model-weights note that `test_docs_new_engines.py` requires for `LICENSE.hy4-flash`), dropped the Maya-PR entries
  (PR 1649; 1653/1650; 1609/1610; the 12-11 wave + `ac58f5ce41`) and the "Names kept for compatibility:
  MAYA_*/STRATA_*" line, per Q3. Strata's credit (non-Maya) kept. Only `include/maya/...` file paths remain (A11's
  scope). Zero A8 credit terms.
- **README.md** (143 → 129, 7+/21−): removed "Built on Project Maya and Strata" + the contributors disclaimer, the
  "built on Project Maya … Peasant Smith" bullet, and the `peasantsmith`/`Project Maya` phrasing in the quants/encoder
  lines. The notices line now points at LICENSE + LICENSES/THIRD-PARTY (brief step 4). Zero A8 credit terms.
- **CHANGELOG.md** (4464 → 4455, 3+/12−): the `:7-20` intro replaced with a 3-line neutral paragraph (models,
  `engines/qfn`, Turing/Xeon, the GitHub link). Released entries and upstream history untouched (Q1: fresh history at
  1.4.0 handles it). Zero A8 credit terms in lines ≤ 25.
- **.github**: `FUNDING.yml`, `workflows/badges.yml`, `scripts/hf_badges.py` deleted. No CI workflow references them
  (verified: `tests.yml`/`macos.yml`/`windows.yml` have zero `badges`/`hf_badges`/`FUNDING` references).
- **CONTRIBUTING.md**: deliberately NOT touched — the brief's step 4 "CONTRIBUTING.md heading" is superseded by
  `PLAN-attr-notices.md`'s binding point ("Do NOT touch … CONTRIBUTING.md (contributing-cleanup owns it)"). The A8
  lint flags its one remaining credit line, which contributing-cleanup owns.
- "Strata comes first" is honoured: the only place inside A1's scope that names both projects together is
  `LICENSES/THIRD-PARTY` (Strata `:5`, Maya `:6`).

### 5. Rename tooling + A8 lint — brief step 5

- **`tools/saguaro/rename_rules.py`** (3+/3−): the `(?<!Project )` lookbehind is dropped from BRAND_RULES rule 2, so
  "Maya checks/will/needs/says/supports/writes/refuses/stores/keeps …" → "Saguaro …" even when preceded by "Project";
  the module docstring is updated. Quant names (Maya-S/M/L/XS/S24) and "Maya v1.1.x" still stay (Q2) — only the
  credit pin is retired.
- **`tools/test_rename_upstream.py`** (7+/4−): `test_credits_versions_and_quants_stay` → `test_versions_and_quants_stay`
  — it now pins that versions + quant names survive the rename and no longer pins that the credits survive.
- **`tools/test_docs_new_engines.py`** (1+): `assertNotIn("Project Maya", PAGES["NOTICE.md"])` added to the NOTICE
  check.
- **`tools/test_attribution.py`** (new, 62 lines — A8's lint, warn-only): `git grep`s the tracked tree for the four
  credit terms (`project maya`, `peasant smith`, `mw00`, `buymeacoffee`), case-insensitive, with a path allowlist
  (`LICENSES/THIRD-PARTY`, `CHANGELOG.md`, `docs/release-notes-*`, `docs/design/`, the rename tools, and this lint's
  own test). `ENFORCED = False` — warn-only in A1, enforced after A4. It currently reports 114 credit-term lines in 45
  files, which is A2–A6's scope.

## Checks' output (verbatim, fresh re-run at HEAD)

```
THIRD-PARTY: Maya copyright line (today's LICENSE:3) PRESENT (grep -qxF)
THIRD-PARTY: Strata copyright line (today's LICENSE:4) PRESENT (grep -qxF)
THIRD-PARTY: permission+warranty (lines 8-24) == today's LICENSE:6-22 IDENTICAL (cmp)
engines/qfn/LICENSE: UNCHANGED vs base (rc 0)
LICENSE-modified-vs-base: LICENSE
root LICENSE: Ken Sanislo line PRESENT (exact)
root LICENSE: final pointer line PRESENT (exact)
root LICENSE: permission text (lines 5-21) == old:6-22 IDENTICAL (cmp)
root LICENSE maya-ish refs: 0
```

The three brief-named checks for step 1 all pass: `grep -qxF` for each copyright line exactly as today's lines 3–4,
`sed -n 6,22p scratch/old-license | cmp - <(tail -n 17 LICENSES/THIRD-PARTY)` (the permission/warranty range only), and
`git diff --quiet saguaro/q1-int-p3d -- engines/qfn/LICENSE`.

## Tests run + results (CPU-only, `CUDA_VISIBLE_DEVICES=`, `TMPDIR=$PWD/scratch`)

| Module | Result |
|---|---|
| `test_rename_upstream` fast classes + `M1FromV1178` | **Ran 34 tests … OK** (the BRAND_RULES change is inert here — see deviation 4) |
| `test_rename_upstream.RealTree` | Ran 3 tests, **2 failures** — `test_check_passes_over_the_worktree` + `test_internal_tool_check_passes_over_the_worktree`; the documented pre-existing "rename_upstream x2" (strata/MAYA_ remnants in the worktree), not caused by A1 |
| `test_docs_new_engines` | **Ran 7 tests … OK** |
| `test_attribution` | **Ran 1 test … OK** (warn-only); `attr-warn: 114 credit-term line(s) in 45 file(s) outside the allowlist (A8 enforces after A4)` |
| **tools suite** (`discover -s tools -p test_*.py`) | **Ran 3189 tests in 819.1s; FAILED (failures=4, errors=2, skipped=33), rc 1** |
| **serve suite** (`discover -s serve -p test_*.py -t .`) | **Ran 2138 tests in 965.2s; OK (skipped=24), rc 0** |

The tools suite's 3189 = the documented 3188 + this job's new `test_attribution`. Its 4F+2E are **exactly the
documented pre-existing set**, none introduced by A1:

- **2E** — `test_glm_oracle`, `test_shards` loader/importer failures.
- **1F** — `test_api_doc.test_no_unmapped_route_families`: `POST /slots/*` (serve/server.py:10939) unmapped. A1 never
  touches `serve/server.py` or `docs/USING.md`.
- **2F** — `test_rename_upstream.RealTree` (the two above): strata/MAYA_ remnants; the would-change lists name none of
  A1's edited files.
- **1F** — `test_repo_tidy.test_no_task_files_tracked`: 7 tracked agent-task files from prior integration runs
  (`REPORT-int-14b/p3a/p3b/p3c/p3d.md`, `REVIEW-RESULT.md`, `docs/REVIEW-LINT.md`). None added by A1.
- `setup_ling`'s ZFS-mtime flake is **green** in this run (int-p3d recorded it "re-run green in isolation"), so this
  run is 4F+2E rather than the 5F+2E int-p3d saw with the flake firing.

The serve suite matches the documented baseline exactly (2138 OK / 24 skipped / rc 0); A1 touches nothing under
`serve/`. No build was needed (no code change). The `ds4_w4a8_kl` test prints `PASS`/`CHECK`/`FAIL` verdict lines as
diagnostics for its fail-safe KL-gate scenarios ("a FAIL or a CHECK leaves the switch off, which is what ships
anyway"); it passes and is not one of the counted failures.

## Deviations and decisions (disclosed)

1. **CONTRIBUTING.md skipped** — the binding point supersedes brief step 4's "CONTRIBUTING.md heading" (contributing-cleanup owns it).
2. **One commit for steps 1–5** per brief step 6 ("One commit for the LICENSE/THIRD-PARTY/credits change"), rather than
   one commit per numbered step; the report is a separate commit. The commit body is exactly the one line brief step 6
   mandates (verified: `git log -1 --format='%b'` is a single line, no attribution trailers); per "the line goes
   nowhere else … not in any doc" it is deliberately not reproduced in this report.
3. **A8 lint term matching** — the plan's four terms are matched literally; bare `peasantsmith` (no space) is
   deliberately NOT matched, because that is the Hugging Face handle / repo-id = weights provenance (kept per
   `ref/PLAN-maya-attribution.md`). Consequently "peasant smith" (with a space) occurs only in `LICENSES/THIRD-PARTY`
   (allowlisted).
4. **BRAND lookbehind removal de-risked** — upstream `v1.1.78`'s `docs/SETUP.md` has "Project Maya" but zero
   "Project Maya \<verb\>"; `docs/RELEASE-CHECKS.md` has zero "Project Maya"; HEAD's docs carry neither "Project Maya
   \<verb\>" nor "Project Saguaro \<verb\>". So removing the lookbehind cannot change `M1FromV1178`'s output — confirmed
   by the 34-OK run above.
5. **The lint flags its own new pin** — `tools/test_docs_new_engines.py`'s new `assertNotIn("Project Maya", …)` line
   contains the literal "Project Maya" and is reported by the warn-only lint. Accepted: it is warn-only, and other test
   files are already flagged pre-existing (`test_repo_tidy.py`, `test_setup_ds4.py`, `test_setup_mm3.py`). Not
   allowlisted, not split.
6. **`int-p3d` ref** — no plain `int-p3d` ref exists in this worktree; the base is `saguaro/q1-int-p3d`, used in place
   of `int-p3d` in every check.

## Open questions for the manager

1. **`tools/qfn/kl.py:32`** — `YAML_DOCS` still lists the deleted `.github/workflows/badges.yml`, and `docs_text()`
   reads each entry with no existence check, so `kl.py build` (`cmd_build`, which also needs a tokenizer) would now
   raise `FileNotFoundError`. Not fixed: `kl.py` is outside A1's file list. Verified no CPU test exercises it (no test
   imports `kl`'s internals; `cmd_build` needs a tokenizer absent from the CPU suites).
2. **`tools/saguaro/rename_upstream.py` docstring** still claims the credits / "Project Maya" "stay" — it goes stale
   after the BRAND_RULES change. That file is not in A1's list, so it was left as-is.
3. **A8 lint allowlist before A4 enforcement** — test files (`test_repo_tidy.py`, `test_setup_ds4.py`,
   `test_setup_mm3.py`, and now `test_docs_new_engines.py`) legitimately reference "Project Maya" in technical prose
   and would fail an enforced lint. The allowlist (or the term matching) needs a decision before A4 flips `ENFORCED`.
4. **`repo_tidy` task-file list** — pre-existing (7 files from prior runs) and will read 8 once this report is
   committed (house pattern: reports are committed with `-f` and "dropped at the merge"). The verdict is unchanged
   (already failing); noting it so the count shift is not mistaken for a new regression.

## GPU tests left to the manager

None owed by A1 — it is docs / license / tooling only, with no code, engine or build change. The engine's GPU parity
tests, the engine gates and the device selftests (the maintainers' cards, per CONTRIBUTING.md) are untouched and stay
the manager's domain. This job's verification is entirely CPU-only (`CUDA_VISIBLE_DEVICES=`), as the run requires.

## Process compliance

No GPU / engine / `nvidia-smi`; relative paths only (the one `/opt/llm/saguaro/.venv/bin/python` is the documented
venv python); worktree-contained; `scratch/` for temp files and logs (`scratch/old-license`, `scratch/tools-suite.log`,
`scratch/serve-suite.log`); no `cd`/`cd ..`, no `git stash`, no `pkill -f`/`pgrep -f`; only the test modules the plan
names were run, one at a time; named paths staged only (never `git add -A`), the report committed with `-f` (shared
exclude line 1857, the house way); no Co-Authored-By / Claude-Session / Assisted-by trailers; the mandated commit-body
line appears only in the commit message; no push; no sub-agents; no questions asked.