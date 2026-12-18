Verdict: MERGE-WITH-NITS

# REVIEW-RESULT.md - job A4 (attr-comments), launcher/tools part - re-review after the fix pass

Reviewed: `git diff 16db01c3afc789de9333b71beee67760b140a1d2..HEAD` (base int-p3d), 9 commits
(`1e903cf085`, `f0f12110ad` original pass; `156699988c`, `b4f32817bf`, `86d5a464eb`, `6f2b4ffb3e`,
`259e25abe0`, `5d98352054`, `cdf6f2d0a7` the fix pass), against PLAN-attr-comments.md,
ref/PLAN-maya-attribution.md (job table A4 + the (b)/(d) inventory), ref/DECISIONS-ken-maya-attribution.md
(Q2/Q4/Q5 binding), and the coder's REPORT-attr-comments.md + FIX-REPORT.md. This is the re-review after
the first pass returned FIX-FIRST; each of its findings (H1, H2, H3, M1, M2, L1, L2) is verified fixed below.
Read-only review; nothing else edited. Working tree held only this file modified at review time.

## Verdict

MERGE-WITH-NITS. The first pass's required-item gaps are closed: every credit-only comment the first
pass flagged in A4's NOW scope is converted, the garbled citation is repaired, the required scripted
artefact is committed and behaves (its `--check` exits 0 on this tree and its apply pass is a no-op),
the report is accurate, and Strata-before-Maya is restored in the two docstrings that name both. The
whole branch is comment/docstring-only: an AST comparison (docstrings stripped) shows the code and every
non-docstring string of all 14 changed .py files byte-identical to the base, so behaviour is unchanged by
construction and the generated-file / collides-with / protected-file rules are trivially satisfied. The
plan-named CPU suites are green (re-run here). What remains are nits and two items the report itself
routes elsewhere (A3's strings, A8's wider lint); nothing blocks the merge.

## Previous findings - verification (all fixed)

- **H1 (required conversions left in A4's NOW scope) - FIXED** (`b4f32817bf`, `6f2b4ffb3e`). Every item
  the first pass listed is converted in the diff: saguaro.py:876-877 (the wrapped "upstream Maya /
  v1.1.84's" -> "(upstream v1.1.84)"), saguaro.py:10761/10848 ("Project Maya's GGUF quant"),
  tools/gguf_fix_arch.py:4, tools/test_setup_ik2.py:134/952, tools/test_setup_ling.py:150/355,
  tools/test_setup_ds4.py:1008/1417 (and :92/1093/1360/1772 the sweep added), tools/ds4/pack_gguf.py:40/517,
  plus tools/ik2_fit.py:4, tools/ling_fit.py:385, tools/test_repo_tidy.py:2, saguaro.py:14236/14380/14432.
  Reviewer sweeps confirm none of the class remains in scope (see "Review checks").
- **H2 (garbled citation introduced at saguaro.py:861-862) - FIXED** (`156699988c`). The comment now reads
  "build/saguaro-ik2 (upstream / # v1.1.74):" i.e. one clean "(upstream v1.1.74)" citation; the duplicated
  "upstream" is gone (verified at saguaro.py:861-862).
- **H3 (required scripted artefact missing; the scratch script buggy) - FIXED** (`259e25abe0`).
  tools/saguaro/rename_attr_comments.py (206 lines) is committed, house-pattern (a tools/saguaro/rename_*.py
  with `--check`). The four scratch bugs are fixed: tools/test_*.py are in scope; docstring bodies are found
  with `ast` (not a same-line `"""` test); citations are matched across the line-wrap (consecutive comment
  lines group into one span); and `--check` writes nothing and exits 1 on any leftover (verified: `--check`
  exits 0 here, and an in-memory apply over all 399 in-scope files changes none).
- **M1 (REPORT-attr-comments.md inaccurate) - FIXED** (`5d98352054`). The report now carries the before/after
  counts, the per-finding fix list with commits, the script and its verification, and a nine-item "what was
  left and why" section naming every keep class; the two real open items (the JSON "_" fields, saguaro.py:5914)
  are listed. The first report's false completeness claims are gone.
- **M2 (no guard in the tree) - FIXED by H3's script.** `--check` is the per-class guard; it exits 0 on this
  tree and would exit 1 on any listed shape left in a comment/docstring. The wider tree-wide lint (strings,
  data files) is job A8's tools/test_attribution.py, a separate job not started here.
- **L1 (Strata/Maya order) - FIXED in A4's file set** (`86d5a464eb`). saguaro.py:5902 and
  tools/test_setup_amd.py:426 now read "an older Strata / Maya install". The one user-visible string that
  names both the other way (saguaro.py:5914) is A3's file set, left for the A2/A3 order pass (report open
  question 2) - see N3 below.
- **L2 (owner prose kept but not listed) - FIXED (documentation)** (`5d98352054`). The report's "left"
  section now names the kept owner-prose / id-adjacent / download-source items (its items 2 and 3).

## Findings by severity

### HIGH

None. No correctness bug: the branch changes no code path, no string and no data file (AST-verified);
the only defect the original pass introduced (H2) is repaired.

### MEDIUM

None.

### LOW / nits (none blocking, no fold demanded of this run)

- **N1 (guard coverage, for A8's awareness).** The committed script's `CHECKS` list flags the shapes A4
  converted plus a bare "Project Maya" and "Maya v<version>", but not every owner-prose shape - e.g. a bare
  "Maya's own <non-repo>" (the "Maya's own GemmEx" at tools/test_hip_compat.py:53 was converted by hand, and
  a regression of it would not be caught) or "Maya's commit ...". The report's M2 claim is accurate as
  scoped ("no 'Project Maya' or listed shape remains"); A8's tree-wide lint is where the wider list belongs.
- **N2 (report enumeration granularity).** REPORT-attr-comments.md's "left" section is organised by class and
  names the classes, but does not enumerate every individual kept instance. A reviewer sweep of standalone
  "Maya" in comments found a handful of id-adjacent / functional lines not individually listed (e.g.
  tools/card_tests/dflash_vs_mtp.py:9 "Upstream Maya offers the DFlash2 drafter on sm_80+ only",
  tools/vision/inkling2v_patch.py:22/45 "an earlier Maya", tools/maya_quants.py:368/373/378/397/517 "a Maya
  quant/size", tools/maya_quant/quantize.py:193, tools/test_models_doc.py:42, tools/test_setup_ds4.py:1200,
  tools/ds4/pack_ernie55.py:1). All fall under the report's named keep classes (Q2 ids, category 5 functional
  references); none is a credit-only comment. Cosmetic only.
- **N3 (carried, routed to A3 - not an A4 gap).** saguaro.py:5914, the user-visible string "it has no record
  of the files it was built from (an older Maya or Strata install's)", names Maya before Strata. It is a
  program string (A3's attr-strings file set), not a comment, so A4 correctly leaves it; changing it here
  would break the branch's comment-only property. The report flags it (open question 2); the A2/A3 order
  pass owns it. Note the adjacent docstring at :5902 is now Strata-first, so the two read inconsistently
  until A3 lands - expected for the job split.
- **N4 (script robustness, cosmetic).** `rename_attr_comments.py`'s `leftover()` reports the start line of a
  comment block rather than the exact matched line, and its apply mode exits 0 even on a file it cannot parse
  (only `--check` exits 1). Neither affects this tree (the apply pass is a no-op and every in-scope file
  parses); noted for the finisher.

## Review checks (per REVIEW-BRIEF.md)

- **Correctness:** no code path altered. An AST comparison with docstrings stripped reports the code and
  every non-docstring string of all 14 changed .py files byte-identical to the base (`saguaro.py`,
  `tools/ds4/pack_gguf.py`, `tools/gguf_fix_arch.py`, `tools/ik2_fit.py`, `tools/ling_fit.py`,
  `tools/maya_quants.py`, `tools/saguaro/rename_internal_maya.py`, `tools/test_hip_compat.py`,
  `tools/test_repo_tidy.py`, `tools/test_setup_amd.py`, `tools/test_setup_ds4.py`, `tools/test_setup_ik2.py`,
  `tools/test_setup_ling.py`, `tools/test_setup_mm3.py`); the 15th .py (tools/saguaro/rename_attr_comments.py)
  is new and standalone. `py_compile` passes on all 15. H2 was the only defect the branch introduced; it is fixed.
- **Behaviour with the feature OFF:** N/A (no feature flag); behaviour is unchanged by construction - the
  runtime code and strings are byte-identical (above), and the one new file is a check script nothing imports
  (verified: the only references to `rename_attr_comments` are in its own docstring/usage).
- **Locks / threads / stdout interleaving:** N/A - no runtime change. The new script shells out to
  `git ls-files` and prints, but is never imported or run by the product.
- **Generated files:** `serve/qfn_engine.py` and its source `engines/qfn/serve/server.py` are both
  byte-identical to the base (0-line diff), so the "generated file changed only via its source + generator"
  rule is trivially satisfied and no generator run was owed.
- **Tests that really exercise the change:** a comment/docstring change has nothing for a test to exercise;
  the guard was to be the committed `--check` script (H3/M2) and A8's lint (not started). No assertion was
  weakened and no test flipped answered->refused: the AST comparison shows every assertion (code) identical,
  and the test-file hunks are docstring/comment text only. The plan-named suites are green (below).
- **Collides-with list respected:** no `src/` or `serve/` path is in the diff (the ref plan's A4 collides-with
  is src/ds4 + src/core for p7-prep-*, and serve for P11); the diff touches only saguaro.py, tools/ and the
  two report papers.
- **Protected files untouched:** LICENSE, LICENSES/, NOTICE.md (A1) and CONTRIBUTING.md are byte-identical to
  the base; no copyright or permission line altered; no authorship claimed. No other A-job's files touched.
- **Quant ids (Q2):** Maya-L/M/S/XS/S24/S-v2 preserved throughout as ids (the AST comparison proves the
  strings/code that carry them are unchanged); only owner prose was stripped from comments/docstrings.
- **Paths / secrets:** no path outside the repo and no secret in the diff or the reports (the only
  path-shaped hits in added lines are the stdlib `tokenize` module name in the new script).
- **Commits:** 9 commits, plain "attr-comments: ..." subjects, no Co-Authored-By / Claude-Session /
  Assisted-by trailers (checked over the whole range), each commit touches only its named paths (no
  `git add -A` sweep), and the branch has no upstream configured (not pushed).

## Tests run (CPU-only, by this reviewer)

- `tools.test_setup_ds4` - 128 tests, OK (scratch/review_test_setup_ds4.log)
- `tools.test_setup_mm3` - 37 tests, OK (scratch/review_test_setup_mm3.log)
  (both are the plan-named suites; the counts match the report's 128 + 37 = 165)
- `python3 -m py_compile` on all 15 changed .py files - OK
- `tools/saguaro/rename_attr_comments.py --check` - exit 0 (clean); an in-memory apply over the 399 in-scope
  files changes none (the apply pass is a no-op)
- AST compare (docstrings stripped) base vs HEAD on the 14 changed .py files - code + strings identical
- Reviewer sweeps of comments/docstrings in scope: no "Project Maya", "Maya's own", "upstream Maya",
  "Maya v<version>", "Peasant Smith", "Maya's commit" or "port of ... Maya" credit shape remains; the 46
  standalone "Maya" hits are all quant-id / repo-id / pack-name / functional references (keep classes)

The other changed test modules (test_setup_ik2, test_setup_ling, test_setup_amd, test_hip_compat,
test_repo_tidy) are not plan-named suites; their branch changes are docstring/comment text only (AST-verified)
and py_compile passes. A full tools/serve/ctest sweep was not run by this review; it is independent of a
comment-only diff.

## GPU tests owed to the manager

None. Every change on this branch is a comment, a docstring or the new standalone check script - no engine
code, no build, no card run. (No CUDA/HIP test binary, no engine and no nvidia-smi was run by this review
either; the two suites above are CPU-only and mock their system interactions.)

## Plan conformance

| # | Required item (source) | Status |
|---|---|---|
| 1 | A4 NOW scope: every credit-only comment in launcher + tools + tools/test_* converted (ref/PLAN-maya-attribution.md A4 job table, file set "launcher, tools, tests"; Q5) | done - commits 1e903cf085, f0f12110ad, b4f32817bf, 6f2b4ffb3e; reviewer sweeps find no credit shape left in scope; script --check exits 0 and its apply pass is a no-op |
| 2 | Q5 (ref/DECISIONS-ken-maya-attribution.md:27): citations -> "(upstream <sha>)" / "(upstream PR #N)"; credit-only comments deleted | done - citations at saguaro.py:862 (upstream v1.1.74), :877 (upstream v1.1.84), tools/ik2_fit.py:4, tools/saguaro/rename_internal_maya.py:2; the "Project Maya's own quants" family neutralised; the garbled :862 repaired (156699988c) |
| 3 | Q2: quant ids Maya-L/M/S/XS/S24/S-v2 stay as ids; strip only owner prose; describe quants by bits and size | done - ids preserved (AST compare: code + strings byte-identical); owner prose stripped from comments/docstrings only |
| 4 | "collides with" files untouched: src/ds4, src/core (p7-prep-ds4, p7-prep-glm-kernels); serve (P11) | done - no src/ or serve/ path in the diff |
| 5 | Do not touch LICENSE, LICENSES/, NOTICE.md (A1), CONTRIBUTING.md, or another A-job's files | done - all four byte-identical to the base; the diff touches only A4's launcher/tools/tests comment set |
| 6 | MIT minimum: copyright/permission text unaltered; no false authorship; Strata before Maya wherever both are named | done for A4's file set - no notice/copyright line touched; the two docstrings naming both (saguaro.py:5902, tools/test_setup_amd.py:426) now read "Strata / Maya" (86d5a464eb). The one user-string instance (saguaro.py:5914) is A3's file set, routed to the A2/A3 order pass (report open question 2; see N3) |
| 7 | Launcher + tools part NOW; src/ and serve/ parts wait for p7-prep / P11 (PLAN-attr-comments.md:11) | done - src/ and serve/ untouched, per the plan's NOW scope |
| 8 | Scripted where mechanical: a tools/saguaro/rename_*.py-style script with --check | done - tools/saguaro/rename_attr_comments.py (259e25abe0), house pattern, --check non-mutating (exit 0 here), apply a no-op, idempotent, comments/docstrings only |
| 9 | CPU suites the plan names stay green at their documented pre-existing set | done - reviewer re-ran tools.test_setup_ds4 (128 OK) and tools.test_setup_mm3 (37 OK), matching the report; comment-only change (AST-verified). A full tools/serve/ctest sweep was not run by this review and is independent of a comment-only diff |
| 10 | Commit messages: plain description, no attribution lines; named paths only; no push | done - 9 commits, plain "attr-comments: ..." subjects, no Co-Authored-By/Claude-Session/Assisted-by, each touches only its named paths, no upstream configured (not pushed) |
| 11 | REPORT-attr-comments.md: counts before/after, what was left and why | done - the report carries the before/after counts (18 original + 24 net fix = 42 lines / 14 files, plus the 206-line script) and a nine-item "what was left and why" section naming every keep class; the two real open items are listed |

No required item is open: rows 1-11 are all done. The first pass's FIX-FIRST triggers (rows 1, 2, 8 were
then not met) are closed by the fix commits above.

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md is not present in this worktree or its git
history - there is no plans/ directory; a comment/docstring-only attribution change in the launcher/tools
touches no SPEC rule).