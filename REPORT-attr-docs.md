# REPORT-attr-docs.md - job A2 (attr-docs) of the Maya attribution plan

Ken 12-18. Base: int-p3d (16db01c3af), branch saguaro/q1-attr-docs. Job per PLAN-attr-docs.md: execute
ref/PLAN-maya-attribution.md's A2 row (the NOW file set only), applying ref/DECISIONS-ken-maya-attribution.md
(Q1-Q13) under the MIT-minimum binding. A1 (attr-notices) has NOT landed on this branch - LICENSE still carries
the Maya line, LICENSES/THIRD-PARTY does not exist yet - which is fine: A2 touches neither (binding: do not touch
LICENSE, LICENSES/, NOTICE.md, CONTRIBUTING.md or another A-job's files).

## What changed

Six commits, each named-path, plain description, no attribution trailers, nothing pushed:

1. **e01d866e3a** - credit prose out of the eight in-scope docs (LING, MI50_VALIDATION, QUANT-PLAN,
   GLM-KDA-GRAPHS, HIP_PEER_PREFILL, DGX_SPARK, EXL3_HIP, AMD_UPSTREAM): "Project Maya's"/"Maya's X" owner
   phrasing dropped or made neutral (the/upstream/neutral - version numbers and commit shas kept, Q5 pattern);
   HIP_PEER_PREFILL's two LostVector/project-maya PR links become plain "upstream PR #15 / #35 / #38" (Q6: no
   upstream URLs in the repo); MI50_VALIDATION's stale `python maya.py --bench/--report` commands become
   `./saguaro.sh --backend hip --config ... --bench/--report` (the file is saguaro.py since the rename; the
   launcher form matches AMD_SAGUARO.md/DGX_SPARK.md usage); AMD_UPSTREAM.md's comparison line names Strata only
   (Strata-before-Maya where both were named - the Maya name simply drops, the v1.0.4 sha stays).
2. **51fd5a47ac** - **Q6: delete docs/UPSTREAM.md** (88 lines: the upstream intake guide, naming the source repo
   and its mw00/project-maya remote; the intake policy lives outside the repo per Q6, plans/UPSTREAM-SOURCES.md,
   Ken's side). No in-scope file linked it (checked); the links that remain are in files other jobs own (open
   question 2).
3. **2380e4fe59** - **Q7: BENCHMARKS.md** - the whole "Reported by users" section deleted (five per-model tables;
   every row's Release column is a v1.0.x/v1.1.x Maya release and the #numbers are old-tracker issues - the
   section's own line said "measured by their owners on Project Maya releases, not by us"). "Measured on
   Saguaro" keeps every row (ours + the community reports on Saguaro 1.2.x/1.3.x; quant ids intact per Q2). The
   page intro now describes only what remains. **The branch-contact check the binding asked for**: BENCHMARKS was
   on A2's exclude list ("files active branches touch"), but no active branch touches it - the named colliding
   branches (docs-speeds-refresh, int-1312c, int-14d, int-p8a, p11-server-split-e/f, p4-unit-7, int-p11b,
   int-p6c, doc-p6-settings-guide, gh-speed-reports) each show 0 commits touching docs/BENCHMARKS.md that are not
   already in HEAD, and the survey's own docs/ collision list omits it; only dead dev-era branches (batch129
   trial, mp5-metal-yarn, p126b-readme, u92*, test/p125-card*) carry unmerged commits there. So per the binding
   clause ("A2b's later list if a branch touches it - check") it is handled now, not deferred. DGX_SPARK.md's one
   sentence that pointed at a deleted row (the 16.5 tok/s DGX Spark community row, v1.1.15, @ericoh88) now states
   the earlier measurement without the dead link. No other file links the deleted section or its anchors
   (grep for #reported-by-users / speed-benchmarks anchors: none).
4. **e4674bd0ee** - the six bench/results/MAYA-*.md pages: "Project Maya's largest/larger quant", "through
   Project Maya's engine (Maya's scoring tools)", "Maya's loop/long-context test" become neutral phrasings. Every
   measurement number, the quant ids and the Hugging Face repo links stay (Q2/Q4: ids and download sources are
   data; the pages are where a download is offered).
5. **c2e9c12d3f** - tools/maya_quant/MODEL_CARD.md loses `quantized_by: peasantsmith` and the `project-maya`
   tag (Q4: the quant credit goes; the card is a draft - open question 5); data/hy4-hot-seed/README.txt's "from
   upstream Maya v1.1.75" becomes "from upstream v1.1.75" (version kept, name dropped). The .github/ISSUE_TEMPLATE
   test-report.md's one Maya hit is `maya-setup.log` - pinned by tools/test_docs_testing.py and A3's file
   ("maya-setup.log -> saguaro-setup.log (+ docs that name it)"), so untouched.
6. **this report** (committed with -f: REPORT-attr-docs.md is on the shared exclude, the house way for the
   integration records; the same exclude already lists PLAN-attr-docs.md and ref/).

Files changed (18 + this report): docs/{AMD_UPSTREAM,BENCHMARKS,DGX_SPARK,EXL3_HIP,GLM-KDA-GRAPHS,
HIP_PEER_PREFILL,LING,MI50_VALIDATION,QUANT-PLAN}.md, docs/UPSTREAM.md (deleted),
bench/results/MAYA-{L,M,S,S24,S-V1,S-V2}.md, tools/maya_quant/MODEL_CARD.md,
data/hy4-hot-seed/README.txt, REPORT-attr-docs.md.

Scripted where mechanical: the verification sweep is scratch/attr_docs_check.py (--check: rc 1 on any remaining
credit prose over the job's file set; --counts: per-file maya/peasant/mw00 line counts before (via git show of
16db01c3af) and after; it prints the kept-id contexts for the eyeball and allows the HF repo-id form
`peasantsmith/...`). The edits themselves are prose judgment calls, not a mechanical rename - no
tools/saguaro/rename_*.py-style rule table applies to sentences; the plan's scripted-rename jobs are A6/A9/A11.

## Counts before/after (the job's NOW file set)

`maya|peasant|mw00` matching lines, in-scope files (docs/*.md minus the excluded/A2b/history sets, the six
bench MAYA pages, MODEL_CARD.md, the seed README, the issue template):

- **before 342 lines / 32 files, after 192 lines / 31 files** (UPSTREAM.md's 20 lines left with the file).
- Credit-prose patterns remaining (scratch/attr_docs_check.py --check): **0** - no "Project Maya", no "Peasant
  Smith", no bare `peasantsmith`, no `mw00`, no buymeacoffee, no upstream-repo URL/project-maya tag, no "Maya's"
  owner possessive, no `maya.py`, no "by Maya".
- Per file (before -> after): BENCHMARKS 118->9, MI50_VALIDATION 39->32, LING 13->11, MAYA-S24 16->16,
  AMD_RDNA4 12->12, GLM5-FLASH 12->12, MAYA-L 13->13, MAYA-S 9->7, MAYA-S-V1 10->9, MAYA-M 10->9, METAL 7->7,
  DGX_SPARK 7->6, AMD_EXPERT_KERNELS 6->6, QUANT-PLAN 6->5, MAYA-S-V2 5->5, GLM-KDA-GRAPHS 4->3,
  hy4-hot-seed/README 4->3, AMD_UPSTREAM 3->2, EXL3_HIP 3->3, HY4_PP 3->3, RESPONSES 2->2, S3-9070 2->2,
  HIP_PEER_PREFILL 2->1, EXL3_RDNA4 2->2, MODEL_CARD 7->5, UPSTREAM 20->0, TESTING 1->1, ds4-draft-timing 1->1,
  ds4-skip-unpicked 1->1, EXL3_HIP_SCALAR_ROWS 1->1, GLM_MMQ_CORRECTNESS 2->2, test-report 1->1.
  (Classifier counts are approximate to a few percent, as the plan's inventory says; every remaining line was
  eyeballed in the kept-id sweep.)
- **What the remaining 192 lines are, and why they stay** (Q2: ids stay, only owner prose goes):
  - ~129 quant-id lines: Maya-L/M/S/XS/S24/S-v1/S-v2 and their config/model/file forms
    (`ling-3.2-air-maya-s`, `deepseek-maya-s`, `Hy4-Flash-Maya-S`, `GLM-5.3-Flash-Maya-S-IQ2_XXS-*.gguf`,
    `maya-maya-s-v2-iq2_xxs.json`, `data/hy4-expert-hot-Hy4-Flash-Maya-*.bin`, the MI50 pack-file hash labels
    "Maya-M index.txt: ..."). They are the files' published names and users' on-disk ids.
  - ~59 build-id lines: `MAYA_*` CMake options/macros, `maya`/`maya-ds4`/`maya-metal`/`strata-device` targets,
    `include/maya/...` paths, `maya::` namespaces, the `../maya-mi50-control` worktree dir, RESPONSES.md's
    factual "legacy `STRATA_` and `MAYA_`" env-key sentence. Renaming them is A9 (build names, after P4) and
    A11 (include tree, after P4); docs written to new names before the rename lands would be wrong.
  - 2 `maya:` metric names (RESPONSES.md, ds4-draft-timing.md) - A10's dual-emit migration (after P11).
  - 2 `maya-setup.log` mentions (TESTING.md, the issue template) - pinned by tools/test_docs_testing.py; A3
    renames the log and updates the docs and the test together.
  - The S3-9070-CPU-LANE.md quote of the lane's own code comment ("Maya-S24's 7.5 MB experts") stays verbatim
    until A4 changes the comment itself (open question 6).

Left alone, by the plan or by the binding: docs/design/** and docs/triage/** and docs/release-notes-1.2.*
(history, section (e); legacy-names.md lists docs/triage among the history files that "name both sides on
purpose"); CHANGELOG.md (A5/Q1); the excluded docs (MODELS, SETUP, INKLING2*, AMD_SAGUARO, INTEL_ARC,
DGX_SPARK_BUILD, HY4-FLASH, ERNIE55, DIVERGENCE, SPEEDS - active branches) and A2b's list (SETTINGS, FEATURES,
TUNING, USING, WINDOWS, RELEASE-CHECKS - after int-14e + int-1312c + int-p6c); README.md, NOTICE.md, LICENSE,
CONTRIBUTING.md, .github/FUNDING.yml, badges (A1); saguaro.py/setup.py/engine strings and User-Agent (A3);
credit-only comments (A4); the carried upstream CHANGELOG history (A5); tools/maya_*.py modules and the
`import saguaro as maya` alias (A6); serve/web (A7); the lint (A8); tools/ling/download.json and the other
download tables (data - Q2's "stop offering peasantsmith downloads" is A3's saguaro.py change, and Q2's
per-model replacement list / no-replacement report is owed to Ken from that job); tools/saguaro/rename_rules.py
and its test (A1/A8).

## Tests run and their results (CPU only, one at a time, logs under scratch/)

The plan names the CPU suites for the attribution jobs (A1's brief: "tools (the documented pre-existing set),
serve; no build needed (no code change)"); PLAN-attr-docs says they stay green at their documented
pre-existing set. Docs-only change, zero code delta, no build tree in this worktree - so exactly tools + serve
were run; ctest was not (no build; a docs-only diff cannot change it - the plan's own A1 precedent is "no build
needed"; disclosed as the one suite not run).

- **tools suite** - `CUDA_VISIBLE_DEVICES= TMPDIR=$PWD/scratch .venv-python tools/run_tests.py`
  (scratch/tools_suite.log): **3188 tests in 706.4s - 3148 ok, 33 skipped, 5 failures + 2 errors, rc 1** -
  the documented pre-existing set, exactly (int-p3d/REVIEW-RESULT's 3188/3148/33/5F+2E):
  - ERROR `test_glm_oracle`, `test_shards` - the documented importers (ref/ absent from this worktree);
  - FAIL `test_rename_upstream` x2 (`test_check_passes_over_the_worktree`,
    `test_internal_tool_check_passes_over_the_worktree`) - the documented stale-name checks. Verified against
    the log: the files they flag (docs/design/arch14/D-handshake.md, engines/qfn/tests/prefill/*,
    include/maya/*, runtime/*, serve/test_paul_*.py, tools/card_tests/*, ...) contain **none of the 18 files
    this job touched**, and "UPSTREAM" appears nowhere in the log - the docs/UPSTREAM.md deletion changed
    nothing for the rename tools (their skip-list entries are plain strings; test_rename_upstream.py:191 uses
    the path as a string only, no existence check);
  - FAIL `test_api_doc.test_no_unmapped_route_families` - documented pre-existing;
  - FAIL `test_repo_tidy.test_no_task_files_tracked` - the documented category (tracked task papers): its list
    is the seven pre-existing names (REPORT-int-14b, REPORT-int-p3a/b/c/d, REVIEW-RESULT.md,
    docs/REVIEW-LINT.md), all in the tree before this job; none is a file A2 added. Committing this report with
    -f adds REPORT-attr-docs.md as an eighth name - the same expected shift the int-p3d record documents ("its
    list shifted by one name ... as expected"); the merge drops the papers (Q12/house rule);
  - FAIL `test_setup_ling.Steps.test_model_step_checks_the_sha256` - the documented ZFS-mtime flake; re-run
    alone (the documented handling): **OK** (scratch, 1 test, rc 0).
- **serve suite** - `CUDA_VISIBLE_DEVICES= TMPDIR=$PWD/scratch .venv-python -m unittest discover -s serve -p
  "test_*.py" -t .` (scratch/serve_suite.log): **Ran 2138 tests in 1023.3s - OK (skipped=24), rc 0** - matches
  the documented baseline exactly (int-p3d: 2138 tests, 0F/0E/24S). The two plan-named load flakes
  (test_load_crash, test_starting) did not fire; the re-run clause was not exercised.
- **GPU tests owed to the manager: none.** This job changes no code (docs + one deleted doc + two text/data
  files); the plan names no card work for A2 ("No card time: no job changes engine behaviour" - the plan's
  order section). Nothing was built, no engine ran, no nvidia-smi.

## Open questions for the manager

1. **A1 is not in this branch.** The MIT floor's "only place Maya/Strata are named is LICENSES/THIRD-PARTY"
   completes when A1 (attr-notices) lands: root LICENSE rewrite, LICENSES/THIRD-PARTY, NOTICE.md/README/
   CONTRIBUTING credits, FUNDING/badges deletion, rename_rules BRAND_RULES, A8 warn-only lint. A2's branch is
   orthogonal (disjoint files) but should merge after A1 so the tree never sits with docs stripped and the root
   LICENSE still Maya's for long.
2. **Links to the deleted docs/UPSTREAM.md remain in files other jobs own**: ROADMAP-polystrata.md,
   ROADMAP-q36.md, ROADMAP-qwen38-27b.md (task papers - Q12: not edited), docs/DIVERGENCE.md (excluded - active
   branches), docs/design/arch14/legacy-names.md (history), tools/saguaro/rename_rules.py + rename_upstream.py +
   test_rename_upstream.py (A1/A8's file set; their references are comments/skip-list strings - nothing breaks,
   the stale pointers are cosmetic).
3. **Two excluded docs cite numbers from the BENCHMARKS rows Q7 deleted**: docs/SETUP.md:11 ("users' 2x Tesla
   P40 at 28.0 tok/s and 3x Tesla P100 at 17.9 tok/s with GLM, #212/#214 and #479/#504") and
   docs/DGX_SPARK_BUILD.md:97,104 ("the benchmark table already carried a DGX Spark row - 16.5 tokens/s ...").
   Both files are on A2's exclude list (active branches touch them); whoever owns them (docs-speeds-refresh /
   A2b) should drop the citations or re-point them. The links themselves still resolve (the #how-fast-is-it and
   #measured-on-saguaro anchors remain).
4. **bench/results files outside A2's named set still carry "Project Maya"**: PROGRESS.md ("# Project Maya -
   GLM-5.3-Flash progress log") and the dated run logs 2026-10-05-glm-single-gpu, 2026-10-06-glm-spec ("on
   Project Maya"), 2026-11-02-4gpu-4x128k (quant ids + MAYA_* env names in a historical tuning record). They
   are historical measurement records and the job table names only bench/results/MAYA-*.md - left alone. A8's
   lint allowlist must cover them (or a later pass cleans them) or the enforced lint will fail on them.
5. **MODEL_CARD.md's `quantized_by`**: the field is gone with the owner credit (Q4). When the card is actually
   used for a published repo, what should `quantized_by` say - Ken's call (the card is a draft; the published
   repos' own cards live on Hugging Face, outside this repo).
6. **S3-9070-CPU-LANE.md:16** quotes the lane's code comment verbatim ("the lane's own comment: 'Maya-S24's
   7.5 MB experts'"). The comment is A4's (attr-comments); when A4 rewrites it, the quote should follow in the
   same pass.
7. **MI50_VALIDATION.md keeps its build-identifier mentions** ("The build produced Maya", `--target maya`, the
   `../maya-mi50-control` worktree dir): the CMake target really is `maya` until A9 renames it; docs written to
   the new name beforehand would be wrong. Same for the `maya-metal`/`maya-ds4`/`include/maya` mentions across
   METAL.md, LING.md, EXL3_HIP.md, GLM5-FLASH.md and the rest (A9/A11).
8. **DGX_SPARK.md's quoted benchmark block** is no longer byte-verbatim: its header line read "Project Maya
   v1.1.26 benchmark" (the engine's version string, which A3 changes) and now reads "v1.1.26 benchmark". The
   numbers and the rest of the block are untouched.
9. **The repo_tidy list grows by one** when this report is committed (-f, on the shared exclude - the house
   pattern): REPORT-attr-docs.md joins the flagged task papers until the merge drops them (Q12).

## Rules honoured

Worktree-contained (every path relative; the one absolute path is the documented /opt/llm/saguaro/.venv/bin/python
for the suite runs; git check-ignore read the shared exclude file's rules through git itself, no path listed
outside the worktree). No GPU, no engine, no nvidia-smi, nothing built. No sub-agents. No cd, no git stash, no
pkill/pgrep -f. scratch/ for the logs and the check script. Named-path commits only (never git add -A), plain
messages, no Co-Authored-By/Claude-Session/Assisted-by lines, nothing pushed. serve/qfn_engine.py untouched.
The plan's excluded files and the other jobs' files untouched (the diff is the 18 paths above plus this report).