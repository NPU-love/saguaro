VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT - attr-notices (job A1: strip the Maya attribution to the MIT minimum)

Read-only review of `git diff 16db01c3afc789de9333b71beee67760b140a1d2..HEAD` against
PLAN-attr-notices.md and REPORT-attr-notices.md. The range is two commits: `866cccd45d` (the change -
12 files, +110/-201) and `68620fb6c9` (REPORT-attr-notices.md, +186), so the whole range is 13 files,
+296/-201. Base is int-p3d; the report's note (open question 6) that no plain `int-p3d` ref exists in
this worktree and the base used is `saguaro/q1-int-p3d` @ `16db01c3` is accurate. No attribution
trailers (Co-Authored-By / Claude-Session / Assisted-by) on either commit (checked over the range, not
just the subject). Working tree clean at review time.

## Verdict

MERGE-WITH-NITS. Every numbered item of the A1 brief - executed under PLAN-attr-notices.md's binding
points and Ken's Q1-Q8 - is delivered with a commit and re-verified first-hand here, not taken on the
report's word: the root LICENSE is Saguaro's own with a pointer to the new `LICENSES/THIRD-PARTY`,
whose single block carries both upstream copyright lines exactly as today (Strata first) over the
permission + warranty text byte-identical to the old `LICENSE:6-22`; the credits are out of NOTICE.md,
README.md and the CHANGELOG intro; the funding/badge machinery is deleted; the rename tool's credit pin
is retired; and A8's lint lands warn-only. No correctness bug, no required item skipped, no test
weakened or flipped. The findings are minor and are carried-forward items or sit outside A1's file
list; nothing blocks. The one A1-brief item not done - CONTRIBUTING.md's heading - is excluded by the
binding PLAN-attr-notices.md itself ("Do NOT touch ... CONTRIBUTING.md (contributing-cleanup owns
it)"), so it is not a required item for this job; that reading is set out in Plan conformance row 4
and Finding N2 so the manager can check it.

## Findings by severity

**MEDIUM: none.** No correctness bug found. The load-bearing claims were each re-run or re-read:

- `LICENSES/THIRD-PARTY` (new, 24 lines) - one block only: lead-in `:1`, `MIT License` `:3`, Strata
  copyright `:5` then Maya copyright `:6`, then the old `LICENSE:6-22` permission + warranty text at
  `:8-24`. The brief's three checks re-run: `grep -qxF` for each copyright line exactly as today's
  lines 3-4 (both PRESENT); `sed -n 6,22p` of the base LICENSE `cmp`-IDENTICAL to `THIRD-PARTY:8-24`;
  `git diff --quiet <base> -- engines/qfn/LICENSE` rc 0. Strata-first, per the plan's block and step
  4's "Strata comes first ... never the reverse". No second Strata notice, no URL, no extra line.
- Root `LICENSE` (23 lines) - `MIT License` `:1`, `Copyright (c) 2026 Ken Sanislo and the Saguaro
  contributors` `:3` (grep -qxF exact), the standard MIT permission + disclaimer `:5-21` (cmp-IDENTICAL
  to the old `LICENSE:6-22`), the pointer `Portions of this software are covered by third-party
  notices in LICENSES/THIRD-PARTY.` `:23` (grep -qxF exact).
- Untouched notices - `git diff --name-only <base>..HEAD` over the license paths lists only the root
  `LICENSE` and the new `LICENSES/THIRD-PARTY`; `engines/qfn/LICENSE` and the six model-weight
  `LICENSE.*` (deepseek-v41, ernie55, hy4-flash, minimax-m31, qwen4, qwen-community-1.0) are
  byte-identical to the base.
- Credits out - `NOTICE.md` has zero A8 credit terms (the only `maya` left are `include/maya/...` file
  paths, A11's scope); `README.md` has zero `maya`/credit terms and its notices line now points at
  LICENSE + LICENSES/THIRD-PARTY (`README.md:127`), the license badge still points at `LICENSE`
  (`README.md:10`); `CHANGELOG.md`'s only hunk is the top intro (`:7-20`), the released entries and the
  carried upstream history untouched (the `:4432` buymeacoffee line is in the upstream history A5 owns).
- The mandated commit body - `git log -1 --format='%b' 866cccd45d` is exactly the one line
  (`Play stupid games, win stupid prizes.`), no trailers; the line appears in NO tracked file
  (`git grep --tracked` clean) - only in the commit message and in the untracked task papers
  (PLAN-attr-notices.md:13, ref/PLAN-maya-attribution.md:97,316) that mandate it.
- Generated file - `serve/qfn_engine.py` is a 0-line diff from the base; no source/generator change, so
  no generator run was owed (the rule is trivially satisfied).
- `BRAND_RULES` lookbehind removal is inert - the only behaviour change is for `Project Maya <verb>`
  (the `(?<!Project )` guard dropped, rename_rules.py:227). Re-ran the brief-named test: the 34 tests
  (fast classes and `M1FromV1178`) are OK, and `git grep` finds zero `Project Maya <verb>` in any `.md` in the
  tree (every `Maya <verb>` hit - CHANGELOG.md:2582/2705/4330, docs/UPSTREAM.md:30,
  REPORT-attr-notices.md:76 - is in a skipped file), so the change cannot alter `M1FromV1178`'s output
  or add a `--check` finding. Confirmed claim 4 of the report first-hand.

**LOW / NITS (none blocking, no fold demanded of this run):**

- **N1 (carried from the report's open question 3, to the manager): the A8 lint's allowlist needs a
  decision before A4 flips `ENFORCED`.** `tools/test_attribution.py:20` is warn-only today; when
  enforced it would fail on test files that legitimately quote the terms - `test_docs_new_engines.py:106`
  (A1's own new `assertNotIn("Project Maya", ...)` pin), `test_repo_tidy.py`, `test_setup_ds4.py`,
  `test_setup_mm3.py` - and on `REPORT-attr-notices.md` itself (11 credit-term lines: the report quotes
  the terms to describe the strip). The report's count (114 lines / 45 files) predates the report
  commit; at HEAD the lint reads 125 / 46 (the delta is exactly the report file). `REPORT-*.md` is
  dropped at the merge (house rule), so an enforced lint on main would not see the report; the test
  files would. Not an A1 defect (the lint is warn-only by the plan's design); flagged so A4 does not
  inherit a red enforced lint.
- **N2 (the one A1-brief item not done, and why it is not a skip): CONTRIBUTING.md's heading.** The A1
  brief's step 4 lists "CONTRIBUTING.md heading", but the binding PLAN-attr-notices.md:11-12 says
  "Do NOT touch ... CONTRIBUTING.md (contributing-cleanup owns it)". A1 left it untouched (verified:
  0-line diff), and its one remaining credit line - `CONTRIBUTING.md:27` "## Upstream (Project Maya)
  intake" - is contributing-cleanup's to rewrite (master plan ref/PLAN-maya-attribution.md:144-145, Q6).
  This review reads the binding local plan as governing the job's scope, so the heading is not a
  required item here and the coder's skip is correct, not a deferred deliverable; the reasoning is set
  out for the manager to confirm or overrule. Related carry: `tools/saguaro/rename_upstream.py:17-18`'s
  docstring still says the credits / "Project Maya" "stay", now stale after the BRAND_RULES change -
  that file is outside A1's list (only `rename_rules.py` is in it), so the coder correctly left it and
  flagged it (open question 2).
- **N3 (minor test style, optional): the updated credits test could be stricter.**
  `tools/test_rename_upstream.py:232-238` (`test_versions_and_quants_stay`, renamed from
  `test_credits_versions_and_quants_stay`) uses `assertIn` on four substrings where an `assertEqual`
  against the full expected output would also catch an unintended change elsewhere in the line. This is
  not a weakening that hides a defect - each assertion does catch the regression it targets (the
  `assertIn("Project Saguaro checks ...")` fails if the lookbehind were still there; the
  `assertIn("Maya v1.1.78" / "Maya-S24 ...")` fail if versions/quants were renamed) - and the new input
  (`Project Maya checks`) exercises exactly the changed behaviour, which the old input (a standalone
  `Project Maya`) did not. Noted as an optional strengthening, not a demand.

**INFO (carried from the report, verified consistent):**

- `tools/qfn/kl.py:31-32` - `YAML_DOCS` still lists the deleted `.github/workflows/badges.yml`, and
  `docs_text` (kl.py:171-173) reads each entry with no existence check, so `kl.py build` (`cmd_build`
  :176) would now raise `FileNotFoundError`. `kl.py` is outside A1's file list, so A1 correctly did not
  fix it; re-verified the report's "no CPU test exercises it": the only grep hits are
  `test_ds4_w4a8_switch.py:453` (an `is_file()` assert on a different file, `ds4_w4a8_kl.py`) and
  `test_rename_upstream.py:200` (a path string in a skip-list test) - neither imports kl's build path.
  Carried to the manager (open question 1).
- The BRAND_RULES change yields `Project Saguaro` (the `Project` word stays, `Maya` -> `Saguaro`) for
  `Project Maya <verb>`. That is the intended credit-strip (the name "Maya" is no longer pinned) and is
  disclosed + tested; the residual `Project` is a pre-existing shape of the rule (it replaces only the
  brand word), not a new defect.
- `NOTICE.md:109,186` still say "the credit above covers their code" (Strata). The removed consolidated
  Credits paragraph covered Maya and Strata together, but Strata's per-entry MIT credits remain inline
  above those lines (`NOTICE.md:8,15,25,33,...`), so the reference is not left dangling. Cosmetic at
  most; A2's prose pass can tidy it if Ken wants.
- The report's house-mechanics claims check out: the report was committed named-path (`68620fb6c9`),
  the change commit staged named paths only, and `test_repo_tidy`'s task-file category already fails at
  the base (the report's open question 4 - it reads 8 once this report lands, verdict unchanged).

## What this review re-ran (CPU only, one at a time)

Environment: `CUDA_VISIBLE_DEVICES=` and `TMPDIR=$PWD/scratch` for every run;
`/opt/llm/saguaro/.venv/bin/python`; no GPU, no engine, no `nvidia-smi`, no CUDA/HIP binary, no build
(A1 changes no code). Logs/temp under `scratch/` (e.g. `scratch/old-license`).

- **`tools.test_rename_upstream`** - the fast classes (Settings, Internal, LogPrefixes, Names,
  SharedSkipLists, Brand, FixtureTree, EnginesQfn, Paths) + `M1FromV1178`: **Ran 34 tests, OK** (9.2 s),
  including the renamed `test_versions_and_quants_stay` and every M1 reproduction - this is the
  brief-named module whose BRAND_RULES test changes, and it reproduces the report's 34-OK.
- **`tools.test_rename_upstream.RealTree`** - Ran 3 tests, **2 failures**
  (`test_check_passes_over_the_worktree`, `test_internal_tool_check_passes_over_the_worktree`): the
  documented pre-existing strata/MAYA_ remnants (docs/design/arch14, include/maya, runtime, serve,
  src, tools files A1 never touched). Re-verified the report's claim: none of A1's 12 files appears in
  either would-change list, and the lookbehind removal adds no new finding (zero `Project Maya <verb>`
  in the tree), so these two are pre-existing at the base, not caused by A1.
- **`tools.test_docs_new_engines`** - **Ran 7 tests, OK**, including A1's new
  `assertNotIn("Project Maya", PAGES["NOTICE.md"])` (`test_docs_new_engines.py:106`) inside
  `test_limits_and_licenses_are_said`.
- **`tools.test_attribution`** - **Ran 1 test, OK** (warn-only); prints
  `attr-warn: 125 credit-term line(s) in 46 file(s)` at HEAD (the report's 114/45 predates the report
  commit; see N1).
- **Not re-run here:** the full tools suite (the report's 3189 = 4F+2E+33S) and the full serve suite
  (the report's 2138 OK / 24 skipped). A1 changes no code and touches nothing under `serve/`, and the
  only tools modules its diff touches are the three re-run above; the report's full-suite figures are
  taken at face value, with the two RealTree failures and the repo_tidy task-file category confirmed
  independently. This is disclosed as the one gap against a full re-run; the risk it leaves is negligible
  for a docs/license/tooling change.

## Plan conformance

The binding plan is PLAN-attr-notices.md (the plan "here"), which directs "do exactly ref/PLAN-maya-attribution.md's
A1 brief" under its binding points and Ken's Q1-Q8; it names no PLAN-UPDATE / RCA as binding (none exists in
the tree). Every numbered A1-brief item, each marked done (commit) or not:

| # | A1-brief requirement (under PLAN-attr-notices.md's binding points) | Status |
|---|------------------------------------------|--------|
| 1 | `LICENSES/THIRD-PARTY`: one block - lead-in, `MIT License`, Strata then Maya copyright, old `LICENSE:6-22` byte-for-byte; the three checks (grep -qxF each line, cmp the permission/warranty range, engines/qfn/LICENSE unchanged) | done - `866cccd45d`; all three checks re-run here and pass (block `:1-24`, Strata `:5` first, permission+warranty cmp-identical, engines/qfn/LICENSE rc 0) |
| 2 | Root `LICENSE` = `MIT License` / Ken Sanislo line / standard MIT permission+disclaimer / `LICENSES/THIRD-PARTY` pointer | done - `866cccd45d`; Ken line `:3` + pointer `:23` grep-exact, permission text `:5-21` cmp-identical to old `:6-22` |
| 3 | `engines/qfn/LICENSE` and every other `LICENSE.*` untouched | done - `866cccd45d`; only the root LICENSE changed, engines/qfn/LICENSE + the six model-weight LICENSE.* byte-identical to base |
| 4 | Credits out of README.md, NOTICE.md (header + Maya-PR entries per Q3 + `:378`), the CHANGELOG `:7-20` intro; delete FUNDING.yml / badges.yml / hf_badges.py; README license line -> LICENSE + LICENSES/; Strata-first wherever the two are named together. (The brief also lists the CONTRIBUTING.md heading - excluded by the binding PLAN-attr-notices.md:11-12, contributing-cleanup owns it) | done - `866cccd45d` for everything in scope: NOTICE header + Maya-PR entries + the compatibility-names line out (zero credit terms), README built-on/quant-owner prose out + notices line repointed, CHANGELOG intro neutralised (history untouched), the three .github files deleted, Strata-first in THIRD-PARTY; CONTRIBUTING.md correctly untouched per the binding point - see Finding N2 |
| 5 | `rename_rules.py` BRAND_RULES (credits no longer "stay", quants stay per Q2) + `test_rename_upstream.py`'s credits test + `test_docs_new_engines.py`'s NOTICE check; add A8's lint warn-only | done - `866cccd45d`; lookbehind dropped (rename_rules.py:227) + docstring updated, test renamed/updated to exercise the new behaviour, `assertNotIn` added (test_docs_new_engines.py:106), `tools/test_attribution.py` added with `ENFORCED = False` |
| 6 | One commit; subject a plain description; body exactly `Play stupid games, win stupid prizes.`; the line goes nowhere else; no attribution trailers | done - `866cccd45d` body is exactly the line, no trailers; the line is in no tracked file (only the commit message + the untracked task papers that mandate it) |
| 7 | Suites: tools (the documented pre-existing set), serve; no build needed (no code change) | done - the coder ran tools 3189 (4F+2E+33S, the documented set) + serve 2138 OK / 24 skipped; this review re-ran the brief-named modules (rename 34 OK + RealTree's 2 pre-existing, docs 7 OK, attribution 1 OK); no build owed (serve/qfn_engine.py 0-line diff) - full-suite re-run not repeated here, disclosed under "What this review re-ran" |

No required item is unkept and nothing was passed over for a reason this review rejects. The single
A1-brief line not actioned (CONTRIBUTING.md's heading, row 4) is excluded by the binding plan's own
words, not deferred by the coder for convenience; that distinction is the difference between a merge
verdict and a FIX-FIRST, and it is set out in Finding N2 for the manager to confirm.

## Checks the brief demands

- **Correctness bugs:** none (read the whole diff line by line; see the verdict section).
- **Behaviour with the feature OFF unchanged (byte-identical paths):** trivially satisfied - A1 has no
  feature flag and changes no runtime code. The only behaviour change is the rename tool's BRAND_RULES
  (a dev-tool rule), verified inert over the tree (zero `Project Maya <verb>`; the 34-test +
  M1FromV1178 re-run is green).
- **Locks / threads / stdout line interleaving:** n/a - no code, no threads, no locks added; the change
  is docs / license / a regex / tests.
- **Generated file (`serve/qfn_engine.py`) changed only via source + generator:** satisfied - 0-line
  diff from the base; no generator run owed.
- **Tests really exercise the change:** yes - `test_docs_new_engines.py:106`'s new `assertNotIn` pins
  NOTICE.md credit-free; `test_rename_upstream`'s updated Brand test + `M1FromV1178` exercise the
  BRAND_RULES change; `test_attribution.py` is A8's lint (warn-only by design). All ran green here. No
  test was deleted, and the one test renamed/retargeted (N3) still has teeth and exercises the changed
  behaviour more directly than the old one.
- **No paths outside the repo, no secrets:** the diff's only absolute-path mention is the report's own
  environment line (the documented venv python); no secrets - the only `token`-shaped hits are a
  deleted CI file's `${{ github.token }}` (a GitHub Actions variable, in the deleted
  `hf_badges.py`/`badges.yml`) and `tokenizer` false-positives in the report.
- **Plan conformance:** the table above (VER-6b); the "Rules checked" line below (VER-6a).

## Process notes for this review (disclosure)

- Everything: relative paths only; worktree-contained (no /tmp, no /opt/llm beyond the venv python, no
  other /data/llm folder; `plans/arch-next/` and `ref/SPEC-saguaro.md` are absent here and were not
  sought); temp output under `scratch/` (`scratch/old-license`); the plan's named modules run one at a
  time; no GPU, no engine, no `nvidia-smi`, no build; no sub-agents; no questions asked; no `cd`/`cd ..`,
  no `git stash`, no `pkill -f`/`pgrep -f`; no Co-Authored-By / Claude-Session / Assisted-by lines.
- REVIEW-RESULT.md is the only file written and committed (named-path add, never `git add -A`; the
  int-p3d record it replaces lives in git history at `16db01c3`); no code edited.

## GPU work owed to the manager

None owed by A1 - it is docs / license / tooling only, with no code, engine or build change (the report's
own GPU section says the same, and this review agrees). The engine's GPU parity tests, the engine gates
and the device selftests (the maintainers' cards, per CONTRIBUTING.md) are untouched and stay the
manager's domain; A1's verification is entirely CPU-only, as the run requires.

Rules checked: none touched - plans/arch-next/SPEC-saguaro.md and ref/SPEC-saguaro.md are absent from
this worktree (verified), and A1 changes no rule-governed shipped behaviour (docs / license / a dev-tool
rename regex / tests; no feature flag, no engine or runtime code, the generated file untouched).
tools/review_lint.py on this file: OK.