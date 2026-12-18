# REPORT-attr-comments.md - Job A4: credit-only comments -> "(upstream <sha>)"

Base: int-p3d (16db01c3af). Date: 2026-12-18. Reviewed by REVIEW-RESULT.md (verdict FIX-FIRST);
the fixes are in FIX-REPORT.md, committed after this report.

## What changed

Job A4 converts credit-only comments to "(upstream <sha>)" format and deletes credit-only comments
that carry no useful provenance info (Q5), keeping quant ids as ids (Q2) and never touching
user-visible strings (A3's scope). This is the launcher/tools part; src/ and serve/ wait for
p7-prep-* / P11 (the plan).

### Original pass (1e903cf085 + f0f12110ad) - 6 files, 18 lines

**saguaro.py** (11 lines):
- Line 184: "Project Maya's own quants" -> "quants"
- Line 635: "Project Maya's own quants" -> "quants"
- Line 773: "Project Maya's own GGUF quants" -> "GGUF quants"
- Line 848: "Project Maya's GGUF quants" -> "GGUF quants"
- Line 862: "Maya v1.1.74's" -> "(upstream v1.1.74)"  (garbled: the line above already ended
  with "(upstream" - re-edited by the review fix H2, commit 156699988c)
- Line 877: "Project Maya's GGUF quants" -> "GGUF quants"  (the wrapped citation above it,
  "upstream Maya / v1.1.84's", was missed - re-edited by the review fix H1, commit b4f32817bf)
- Line 8912: "Project Maya's quant" -> "quant" (docstring)
- Line 9572: "Project Maya's quants" -> "quants" (docstring)
- Line 10779: "Project Maya's quant" -> "quant" (docstring)
- Line 14354: "Maya's own repo" -> "the repo"
- Line 15372: "Maya's own repo" -> "the repo" (docstring)

**tools/maya_quants.py** (2 lines): line 1 "Project Maya's quants" -> "quants" (docstring);
line 153 "Project Maya's own quants" -> "quants".

**tools/saguaro/rename_internal_maya.py** (1 line): line 2 "upstream Maya v1.1.75's" ->
"upstream v1.1.75" (docstring).

**tools/test_setup_ds4.py** (2 lines): lines 1659-1660 "Project Maya's quants" -> "Quants" and
"Maya's own" removed (docstring).

**tools/test_setup_mm3.py** (1 line): line 412 "Project Maya's GGUF quants" -> "GGUF quants"
(docstring).

**tools/test_hip_compat.py** (1 line): line 53 "Maya's own GemmEx" -> "the upstream GemmEx".

### Review fixes (REVIEW-RESULT.md H1/H2/H3/L1; commits 156699988c, b4f32817bf, 86d5a464eb,
### 6f2b4ffb3e, 259e25abe0) - 10 files, 26 line edits (24 net: saguaro.py:862 and :877 are the
### two lines above, re-edited), plus 1 new file

**H2** (156699988c): saguaro.py:862 - the garbled "(upstream / # (upstream v1.1.74)):" now reads
"build/saguaro-ik2 (upstream v1.1.74):".

**H1** (b4f32817bf + 6f2b4ffb3e) - the same classes the original pass converted, left unconverted
in others (the scratch script was line-based, skipped tools/test_*.py and read multi-line
docstring bodies as code):
- saguaro.py:876-877 - the wrapped citation "upstream Maya / v1.1.84's" -> "(upstream v1.1.84)"
- saguaro.py:10761, 10848 - "Project Maya's GGUF quant" (the singular the script's patterns
  missed) -> "GGUF quant"
- saguaro.py:14236, 14380, 14432 - "Maya's own repo" / "Maya's repo" -> "the repo" (the phrase
  the original pass converted at :14354/:15372)
- tools/gguf_fix_arch.py:4 - "Project Maya's quants copied" -> "quants copied"
- tools/ik2_fit.py:4 - "(upstream Maya v1.1.74's engine)" -> "(upstream v1.1.74's engine)"
- tools/test_setup_ik2.py:134, 952 and tools/test_setup_ling.py:150, 355 - "Maya's own repo" /
  "Maya's repo" -> "the repo"
- tools/test_setup_ds4.py:92 - "re-hosted in Maya's repo" -> "in the repo"; :1008 "Maya's Q6_K
  pair" -> "the Q6_K pair"; :1093, :1360 "Maya's Q6_K tables" -> "the Q6_K tables"; :1417
  "Maya's Q6_K tables ... from a Maya quant beside it" -> "The Q6_K tables ... from a quant
  beside it"; :1772 "from Maya's repo" -> "from the repo" (the last one: caught by the new
  script's first apply run)
- tools/ds4/pack_gguf.py:40 "the Maya quants' experts" -> "the quants' experts"; :517 "Maya's
  Q6_K tables" -> "the Q6_K tables"
- tools/ling_fit.py:385 - "the Maya quants' types" -> "the quants' types" (the pack_gguf.py:40
  phrase)
- tools/test_repo_tidy.py:2 - "upstream Project Maya's own reference code" -> "upstream's own
  reference code" (the "Project Maya" owner prose in a docstring; A8's lint fails on it tree-wide)

**L1** (86d5a464eb): saguaro.py:5902 and tools/test_setup_amd.py:426 - "an older Maya / Strata
install" -> "an older Strata / Maya install" (the plan's binding: Strata before Maya wherever
both are named). The user-visible string at saguaro.py:5914 names both the same way but is A3's
scope - left for the A2/A3 pass (see "left" item 1).

**H3/M2** (259e25abe0): tools/saguaro/rename_attr_comments.py - the required scripted artefact
(see below).

### Counts, before/after

- Original pass: 6 files, 18 comment/docstring lines.
- Review fixes: 10 files, 26 line edits (24 net lines vs the original pass), + 1 new file.
- Branch total vs base, .py files: 14 files, 42 comment/docstring lines changed, plus the new
  script (206 lines). No code path, no string, no data file touched (all changes are comments
  and docstrings; py_compile passes on every changed file).

## The script (H3/M2)

tools/saguaro/rename_attr_comments.py - the house-pattern (tools/saguaro/rename_*.py) script the
plan asks for ("scripted where mechanical"), replacing the uncommitted scratch/ one:
- comments and docstrings only - tokenize's COMMENT tokens plus the docstrings ast finds - so
  user-visible strings (A3) and code are never touched;
- tools/test_*.py included (the scratch script skipped them; A4's file set is "launcher, tools,
  tests"); src/ and serve/ out of scope until p7-prep-* / P11;
- citation rules handle the shapes wrapped across two comment lines (the blind spot behind H1's
  first item and H2);
- --check writes nothing and exits 1 while any credit-only comment is left (the scratch script's
  --check mutated - it applied edits before exiting 1);
- the rename layer (tools/saguaro/rename_*.py, tools/test_rename_upstream.py) is skipped: it
  spells the old names on purpose, as the plan allowlists it;
- idempotent: no rule's replacement is a rule's match.

Verified: `--check` exits 0 on this tree; the apply pass is a no-op on it (its first run
converted the one leftover at tools/test_setup_ds4.py:1772, committed before the script); the
BOM of tools/pack_index.py is preserved; the rules pass synthetic checks (wrapped citations,
docstring bodies, string exclusion, ids preserved) - scratch/test_rename_attr_comments_rules.py.
This is the guard the tree was missing (M2); job A8's lint (tools/test_attribution.py) enforces
the wider tree-wide list - strings and data files included - after A4.

## What was left and why

### 1. User-visible strings (A3's scope, attr-strings)
Error/help/about/choose strings were NOT changed - they are A3's file set, not A4's:
saguaro.py:300, 2511, 2523, 3136, 3154, 3165, 3474, 3476, 3828, 3830-3831, 3941, 4046, 4060,
4070, 4082, 8941, 9377-9378, 10239, 10379, 10401, 10771, 10816-10817, 10822, 11187, 13750,
13839, 13890, 14058, 14711, 14944, 14957, 15306, 15782, 15792 (the "Project Maya's quant" /
"Maya's NVIDIA engine changed" / "Maya GGUF quants" family); setup.py:1170, 1173 ("Maya's Intel
engine"); tools/ds4/pack_gguf.py:454 (an argparse help string); tools/maya_quant/quantize.py:147
(an argparse default). saguaro.py:5914 ("an older Maya or Strata install's", review L1) is one
of these: A3's, named in the ref plan's A3 list.

### 2. Quant ids and id-adjacent prose (Q2: the ids stay; only owner prose goes)
The ids Maya-L/M/S/XS/S24/S-v2 stay everywhere (spot-checked: the repo tables at saguaro.py:241-594,
QUANTS at tools/maya_quants.py:153-192). Prose that names a quant BY its id stays - it is the id,
not a credit (review L2 asked these to be named):
- saguaro.py:794 "Maya rows are not measured there"; :10794, :11166 "the Maya GGUF quants";
  :14930 "Maya's quants by their setup ids"; :14936, :14993, :15262, :15491 "a Maya size";
  :15160 "for a Maya size (key)"; :14915 "A Maya size's name"
- tools/maya_quants.py:385 "not a Maya quant by their own name"; :410 "a Maya size: its own
  config"; :552 "the Maya tier"
- tools/ds4/pack_gguf.py:21 "v1.1.16's Maya-S; Maya's quants hold them since" (the review kept
  the same shape at saguaro.py:14930; the quoted version names the id'd quant's own history)
- tools/maya_quant/calib.py:1, prep_calib.py:1 "the Maya quants" (the tools build the id'd quants);
  mtp_gguf.py:6 "from a Maya GGUF that has them"
- tools/test_ds4_tp_uneven.py:3 "Maya's n_ff 2304", :50 "Maya's quants at --tp 2" (inside the
  test's C++ string); tools/test_maya_metal.py:240 "what Maya's pictures use" (a v1.1.78 note);
  tools/test_setup_ds4.py:1401 "right below the Maya quants"

### 3. Download-source mentions and HF repo ids (Q2/Q4: the repos stay)
- saguaro.py:677-678 and tools/maya_quants.py:199-200 "baidu's model in peasantsmith's Maya GGUF
  quants" (review L2: the repo id stays; the possessive is undocumented there until now);
  saguaro.py:796 and tools/maya_quants.py:230 "peasantsmith's one GGUF"; saguaro.py:11264
  "in peasantsmith's repo" (CYBER-FROST's)
- tools/data_folders.py:14 "`Maya-data` (upstream Maya's)" (review L2: the earlier setups'
  folder name, dual-read, stays)
- the repo ids themselves (peasantsmith/*-Maya-GGUF) in the tables and tests: data, stay (Q4)

### 4. Code references, build/config/on-disk/format names (not credits)
- include/maya/ paths: tools/check_hip_compat.py, tools/hip_syntax_check.py, tools/host_mem.py,
  tools/mtp_rt.py, tools/gen_env_switch_table.py, saguaro.py:120 (the C++ twin's path)
- engine/target names (maya-ds4, maya-mm3, maya-hy4, maya-vision, the "maya" target):
  tools/build_stamp.py:44-71, saguaro.py:853, :958, :3456, :3784, :3915 and the target= defaults
- config names (maya-<model>.json dual-read): tools/config_names.py, tools/calibrate_draft.py:180,
  tools/calibrate_glm.py:464, tools/qfn_calibrate.py:148, saguaro.py:99, 995, 1010, 1054, 1072,
  2896
- on-disk/state names: MAYA-BUILD.json stamps (saguaro.py:140, 143, 834, 1425, 1466;
  tools/release_gate.py:103, 1499-1603), ~/maya/mtp_cache (tools/glm_mtp_probe.py:18),
  maya-calibrate-/maya-prefill- temp prefixes (tools/calibrate_glm.py:293,
  tools/calibrate_mm3_prefill.py:133) - A10's dual-read migrations
- pack/format names: "a Maya pack (pack/native_experts.txt)" and the maya.recipe key
  (tools/gguf_fix_arch.py:7-8), tools/exl3_pack.py:1 "a Maya pack for an EXL3",
  tools/test_gguf_fix_arch.py:2 "a Maya pack's absolute [offsets]"; libmaya-onemkl.so
  (saguaro.py:2075, our library's name)
- CSS/internal names: tools/setup_look.py:22-38 ("the Maya roles", $maya-*), tools/setup_dash.py
  (the $maya-edge CSS) - the plan's category 5
- "maya.recipe"/"maya-ds4/" folder strings in code: data, stay

### 5. Functional references to the upstream build (they carry information, not credit)
- saguaro.py:1722 "an AMD GPU Maya's HIP build takes (check_hip_pc's list ...)" and :1734 "no AMD
  one Maya runs on" - which build's hardware list applies
- saguaro.py:2077 "oneMKL comes from Intel's own installer ..., never from Maya: its calls are
  compiled here" - a provenance fact (where oneMKL comes from), the opposite of a credit
- tools/exl3_pack.py:640 "unsloth / Maya spell the arch without the hyphen" - the fact behind
  the tool (the spelling both trees use)

### 6. The rename tools (allowlisted by the plan)
tools/saguaro/rename_rules.py:16 and rename_upstream.py:17-18 spell "Project Maya" / "Maya
v1.1.x" as the credits that stay (BRAND_RULES - A1 changes them), and tools/test_rename_upstream.py
pins that behavior; the plan (c) keeps the rename tools as they are and allowlists them in A8's
lint. The new script skips them too.

### 7. src/ and serve/ (wait for p7-prep-* / P11)
Untouched, per the plan: "The launcher + tools part NOW (src/ and serve/ parts wait for p7-prep /
P11)."

### 8. Test file names (A6's scope)
tools/test_maya_*.py and the maya-* module names are not renamed here (A6, py-names). The Maya
prose INSIDE the test files was converted where it was a credit (items above); test names and
the `import saguaro as maya` alias stay.

### 9. Data files (tools/*/download*.json)
The "_" documentation fields and "about" strings inside the JSON manifests keep their owner
prose (e.g. tools/ling/download.json:2 "Project Maya's quants of it", :15 "from Maya's own repo";
tools/ds4/download_gguf.json:355, 536, 622, 695; tools/ds4/download_ernie55.json:2;
tools/ik2/download.json:2, 18, 33). They are data-file fields, not comments - A4 is comments and
docstrings - and the "about" strings are user-visible (A3). Flagged for the manager: whoever
sweeps A3's strings should decide whether the "_" fields go with them.

## Tests run

### Original pass
- tools.test_setup_ds4 + tools.test_setup_mm3 - 165 tests total (128 + 37), all passed.

### Review fixes (re-run, one module at a time, CPU-only)
- tools.test_setup_ds4 - 128 tests, OK (scratch/test_setup_ds4_fixrun.log)
- tools.test_setup_mm3 - 37 tests, OK (scratch/test_setup_mm3_fixrun.log)
- tools/saguaro/rename_attr_comments.py --check - exit 0 (clean); apply pass a no-op
- py_compile: saguaro.py, setup.py (unchanged), tools/maya_quants.py,
  tools/saguaro/rename_internal_maya.py, tools/saguaro/rename_attr_comments.py,
  tools/test_hip_compat.py, tools/test_setup_ds4.py, tools/test_setup_mm3.py,
  tools/test_setup_ik2.py, tools/test_setup_ling.py, tools/test_setup_amd.py,
  tools/ds4/pack_gguf.py, tools/gguf_fix_arch.py, tools/ik2_fit.py, tools/ling_fit.py,
  tools/test_repo_tidy.py - all OK
- synthetic rule checks of the script (scratch/test_rename_attr_comments_rules.py) - OK

The other changed test modules (test_setup_ik2, test_setup_ling, test_setup_amd, test_repo_tidy)
are not plan-named suites; their changes are docstring/comment text only and py_compile passes.
The full tools/serve sweep is independent of this diff's content (the review noted the same).

## GPU work owed

None. Every change on this branch is a comment, docstring or the new check script - no engine
code, no build, no card run. (If house practice wants a full tools/serve CPU sweep or an
integration ctest at merge time, that is independent of this branch's content.)

## Open questions

1. tools/*/download*.json's "_" documentation fields and "about" strings keep owner prose (item
   9 above) - A4 is comments only; A3 (or the manager) should say whether the data-file fields
   are swept with the strings.
2. saguaro.py:5914's "an older Maya or Strata install's" (L1) is a user string in A3's set - the
   A2/A3 order pass owns it.

## Notes

1. Citation format: citations of upstream versions became "(upstream <version>)" per Q5, including
   the two wrapped across comment lines (saguaro.py:861-862, :876-877).
2. Credit-only deletion: comments that were purely credit ("Project Maya's own quants") were
   deleted or neutralized ("quants"); owner prose around ids ("Maya's Q6_K tables") became the
   neutral article ("the Q6_K tables").
3. Docstrings were treated exactly like comments (the scratch script's same-line `"""` check was
   the H3 bug that skipped multi-line docstring bodies).
4. No functional changes: all changes are comments and docstrings; the one new file is a check
   script nothing imports.
5. The scripted artefact is committed (tools/saguaro/rename_attr_comments.py); the scratch script
   that produced the original pass stays in git-ignored scratch/ as the record of what it missed
   (its bugs are H3's (a)-(d), fixed in the committed one).