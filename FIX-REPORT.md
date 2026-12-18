# FIX-REPORT.md - job A4 (attr-comments): the REVIEW-RESULT.md findings, fixed

Verdict addressed: FIX-FIRST. Base int-p3d (16db01c3af), branch saguaro/q1-attr-comments.
Fix commits, in order: 156699988c (H2), b4f32817bf (H1), 86d5a464eb (L1), 6f2b4ffb3e (H1's last
instance), 259e25abe0 (H3/M2, the script), 5d98352054 (M1/L2, the report), plus this file.
Every change is a comment, a docstring, the new check script, or the two reports - no code path,
no string, no data file.

## Findings -> what was changed

### H1 - required conversions missing inside A4's NOW scope - FIXED (b4f32817bf, 6f2b4ffb3e)

Every item the review listed, converted with the diff's own precedent:

- saguaro.py:876-877 - the wrapped citation "upstream Maya / v1.1.84's" -> "(upstream v1.1.84)"
  (the line-wrap the script's line-based regex missed; Q5's citation form, as at :862)
- saguaro.py:10761, 10848 - "Project Maya's GGUF quant" (the singular with "GGUF" in between,
  which matched none of the script's patterns) -> "GGUF quant"
- tools/gguf_fix_arch.py:4 - "Project Maya's quants copied" -> "quants copied" (the phrase
  tools/maya_quants.py:1 got)
- tools/test_setup_ik2.py:134, 952 and tools/test_setup_ling.py:150, 355 - "Maya's own repo" /
  "Maya's repo" -> "the repo" (the phrase saguaro.py:14354/:15372 got; the tests were in scope -
  the script's "skip test files" deferral was the bug, not a reason)
- tools/test_setup_ds4.py:1008 "Maya's Q6_K pair" -> "the Q6_K pair"; :1417 "Maya's Q6_K tables
  ... from a Maya quant beside it" -> "The Q6_K tables ... from a quant beside it" (consistent
  with the diff's own edit at :1659-1660)
- tools/ds4/pack_gguf.py:40 "the Maya quants' experts" -> "the quants' experts"; :517 "Maya's
  Q6_K tables" -> "the Q6_K tables"

The sweep for the same classes found instances the review's enumeration did not list; they carry
phrases identical to ones it did list (or patterns the diff itself converted), so they convert
with them - H1's requirement is the class, not the list:

- saguaro.py:14236, 14380, 14432 - "Maya's own repo" / "Maya's repo" in docstrings: the exact
  phrase the original pass converted at :14354/:15372, three lines' reach away
- tools/test_setup_ds4.py:92 "re-hosted in Maya's repo" and :1093, :1360 "Maya's Q6_K tables" -
  the identical phrases at the flagged :1417/:1008
- tools/test_setup_ds4.py:1772 "from Maya's repo" - missed by the fix list too; the new script's
  first apply run caught and converted it (6f2b4ffb3e), which is the guard working
- tools/ik2_fit.py:4 - "(upstream Maya v1.1.74's engine)" -> "(upstream v1.1.74's engine)": the
  citation class (Q5), missed by the scratch script only because of its H3(b) docstring bug
- tools/ling_fit.py:385 - "the Maya quants' types" -> "the quants' types": the pack_gguf.py:40
  phrase
- tools/test_repo_tidy.py:2 - "upstream Project Maya's own reference code" -> "upstream's own
  reference code": the "Project Maya's own" owner prose in a docstring; A8's lint fails on
  "Project Maya" tree-wide, and M2's note is that A4 should leave launcher/tools clean for it

Deliberately NOT converted (kept, and now named in REPORT-attr-comments.md's "left" section):
quant ids and id-adjacent prose (Q2 - the review's own L2 keeps), download-source and repo-id
mentions (Q2/Q4), functional references to the upstream build (saguaro.py:1722 "Maya's HIP
build", :1734 "no AMD one Maya runs on", :2077 "never from Maya", exl3_pack.py:640),
user-visible strings (A3's scope), the JSON manifests' "_" fields and "about" strings (data
files, not comments - flagged for the manager in the report), and the allowlisted rename tools.

### H2 - garbled citation at saguaro.py:861-862 - FIXED (156699988c)

Line 862 "# (upstream v1.1.74)):" -> "# v1.1.74):", so the comment reads "build/saguaro-ik2
(upstream v1.1.74):" - the citation the base opened, closed once. Comment only. (The script's
citation rules now handle both wrapped shapes - the ling one and this ik2 one - so the defect
cannot come back silently: --check flags any "Maya v<version>" left in a comment.)

### H3 - the required scripted artefact missing; the scratch script buggy - FIXED (259e25abe0)

tools/saguaro/rename_attr_comments.py (206 lines), the house pattern (a tools/saguaro/rename_*.py
with --check, like rename_internal_maya.py), with all four bugs fixed:

- (a) tools/test_*.py are in scope now (A4's file set is "launcher, tools, tests")
- (b) docstring bodies are found with ast (the first string statement of module/class/def), not
  by `"""` on the same line - multi-line docstring bodies are converted regions now
- (c) citations are not line-bound: consecutive comment lines group into one block span, so the
  wrapped shapes ("... - upstream" / "# v1.1.84): ..." and "(upstream" / "# Maya v1.1.74's): ...")
  are matched and rewritten as units
- (d) --check never writes: it reports file:line per leftover and exits 1; only the default run
  mutates, and only inside convertible regions

Beyond the four: comments and docstrings only (tokenize + ast), so user-visible strings (A3) and
code are never touched; the rename layer (tools/saguaro/rename_*.py, test_rename_upstream.py) is
skipped as the plan allowlists it; src/ and serve/ stay out until p7-prep-* / P11; tools/pack_index.py's
UTF-8 BOM is preserved; idempotent (no rule's replacement is a rule's match).

Verified: --check exits 0 on this tree; the apply pass is a no-op on it (its first run converted
the one real leftover, test_setup_ds4.py:1772); synthetic rule checks pass (scratch/test_rename_attr_comments_rules.py:
wrapped citations, docstring bodies, string exclusion, ids/paths/functional keeps, idempotence).
The scratch script stays in git-ignored scratch/ as the record of what it missed.

### M1 - REPORT-attr-comments.md inaccurate - FIXED (5d98352054)

Rewritten: the original pass's 18 lines kept as the record (with :862/:877 annotated as the two
lines the review re-edited), the review fixes listed per finding with their commits, the script
and its verification recorded, and "what was left and why" made complete - every leftover class
named with line references, including the H1 leftovers' disposition. The false claims ("Open
questions: None. The changes follow the plan exactly", "converted ... or deleted" as if complete)
are gone; the two real open items (the JSON "_" fields, saguaro.py:5914's string) are listed.

### M2 - no guard in the tree - FIXED by H3's committed script

The tree now records and verifies the conversion: tools/saguaro/rename_attr_comments.py --check
exits 1 on any credit-only comment left in the launcher/tools (tests included), so an H1-style
leftover is no longer invisible. The tree-wide lint (strings, data files, the wider A8 list) is
job A8's tools/test_attribution.py - a separate job, not started here; A4 leaves the
launcher/tools comments clean for it (no "Project Maya" or listed shape remains in any
comment/docstring in scope - --check and grep both confirm).

### L1 - Strata/Maya order - FIXED where A4's file set allows (86d5a464eb)

- saguaro.py:5902 (pack_foreign's docstring) and tools/test_setup_amd.py:426 (PackCheck's
  docstring - the same phrase, which the review did not list) now say "an older Strata / Maya
  install" (the plan's binding: Strata before Maya wherever both are named).
- saguaro.py:5914 NOT changed: "an older Maya or Strata install's" is a user-visible string -
  A3's scope (the ref plan's A3 list names it, and A3 owns the tests that pin such strings).
  Changing it here would end this branch's comment-only property. The review routed L1 to the
  A2/A3 order pass; the docstrings of A4's file set are now in order, the string stays with A3.

### L2 - owner prose kept but not listed in the report - FIXED (5d98352054, documentation only)

Nothing converted - the review's judgement (defensible under Q2/Q4: ids and download sources
stay) stands. REPORT-attr-comments.md's "left" section now names every item the review listed:
saguaro.py:677-678 and tools/maya_quants.py:199 ("peasantsmith's Maya GGUF quants"), saguaro.py
:794 ("Maya rows"), :10794, :11166 ("Maya GGUF quants"), :14930 ("Maya's quants"), :14936,
:14993, :15491 ("Maya size"), tools/maya_quants.py:410, tools/data_folders.py:14 ("`Maya-data`
(upstream Maya's)") - plus the same-class items the sweep found (saguaro.py:796, :11264, :14915,
:15160, :15262; tools/maya_quants.py:230, :385, :552; tools/maya_quant/calib.py:1,
prep_calib.py:1, mtp_gguf.py:6; tools/ds4/pack_gguf.py:21; tools/test_ds4_tp_uneven.py:3, 50;
tools/test_maya_metal.py:240; tools/test_setup_ds4.py:1401).

## Not done, and why

- src/ and serve/ comment passes: the plan defers them to p7-prep-* / P11 ("The launcher + tools
  part NOW").
- User-visible strings (the "Project Maya's quant" family, setup.py:1170/1173, :5914): A3's file
  set; A4 is comments and docstrings.
- tools/*/download*.json's "_" documentation fields and "about" strings: data files, not comments;
  flagged for the manager in the report's open questions.
- Job A8's lint (tools/test_attribution.py): a separate job; this branch leaves the comments clean
  for it and commits the per-class guard it can build on.
- A6 test renames (test_maya_*.py), A9 build names, A10 on-disk names: other jobs' file sets.

## Tests run (CPU-only, by this run)

The plan-named suites, one module at a time (the documented pre-existing set):

- tools.test_setup_ds4 - 128 tests, OK (scratch/test_setup_ds4_fixrun.log)
- tools.test_setup_mm3 - 37 tests, OK (scratch/test_setup_mm3_fixrun.log)

Plus, on the changed files: py_compile on all 15 .py files the branch's diff touches (setup.py
compiled as a sanity check too, though untouched) - OK; tools/saguaro/rename_attr_comments.py
--check - exit 0; its apply pass - no-op;
the synthetic rule checks (scratch/test_rename_attr_comments_rules.py) - OK. The other changed
test modules (test_setup_ik2, test_setup_ling, test_setup_amd, test_repo_tidy, test_hip_compat)
are not plan-named suites; their branch changes are docstring/comment text only, covered by
py_compile. A full tools/serve sweep or integration ctest is independent of this branch's content
(the review noted the same).

## GPU tests owed to the manager

None. The branch is comment/docstring-only Python in the launcher/tools plus one standalone
check script - no engine code, no build, no GPU path; nothing here needs a card run. (No CUDA/HIP
test binaries, no engine, no nvidia-smi were run by this fix pass either.)

## Process notes

- One commit per fix, named paths only, plain subject lines, no attribution trailers, no push.
- REVIEW-RESULT.md is left in the working tree exactly as the reviewer wrote it (unstaged): it is
  the review's file, not this run's to commit.
- Worktree-contained throughout: relative paths only, temp files and logs under scratch/, no cd,
  no git stash, no pkill/pgrep -f, no sub-agents.