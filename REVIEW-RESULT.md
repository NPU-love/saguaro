VERDICT: MERGE-WITH-NITS

Read-only review of `git diff 03991d8aa7260178d0bd328d8dad13b285ba5427..HEAD` (HEAD c2bc8dda77; two commits, 2 files
+290/-0: REPORT-p1-deletions-b.md new, tools/saguaro/rename_rules.py +11 - one EXC_TEXT entry) against
PLAN-p1-deletions-b.md and REPORT-p1-deletions-b.md. The plan's four items are the binding items: the plan names
ref/PLAN-migration.md P1 item 1 as its source (the A9 3.1 deletion batches - setup_mac.py, duplicate dev utilities,
legacy env fallbacks are batch B; dsv41 / engines/qfn/serve+extract / ref/ / ggml-duplicate are the other batches),
and no PLAN-UPDATE or RCA exists for this task (none on disk, none tracked - verified), so there is nothing further
to bind. No item is left undone and the coder deferred nothing the plan asks: the three deletion subjects were
already carried by verified ancestors of HEAD, and this batch's work was the residue - evidence, the
replacement-path table, the pairs list, the enumeration, one gate repair, the runs. Every report claim was
re-verified independently this pass; the counts, gates and line citations all hold. One NIT (a report-completeness
gap in the stale-comment inventory) and three INFOs (two pre-existing reds already escalated by the report, one
unstated scan-exclusion). No correctness bug; no test changed anywhere in the diff; no weakened assertion.

## Findings by severity

### NIT-1 (report completeness, non-blocking): two stale env-name comments in the QFN engine kernels are not in the report's stale-comment inventory

REPORT:144-153 lists the stale comments it found (the GLM kernel headers, listed not edited, engine workstream's).
My own scan found the same category twice more in the QFN engine kernels, which the inventory omits:

- engines/qfn/src/kernels/expdec_bench.cpp:15 - "the environment's STRATA_EXPDEC_* or its default": no code reads
  any STRATA_EXPDEC_* from the environment; the run-time read is SAGUARO_EXPDEC_MINB
  (engines/qfn/src/kernels/cuda/iq_kernels.cu:4259, `env_int_or("SAGUARO_EXPDEC_MINB", STRATA_EXPDEC_MINB)` - the
  STRATA_ name there is a compile-time macro default, iq_kernels.cu:2577-2578).
- engines/qfn/src/kernels/cuda/qsa_decode_attn.cu:979 - "the environment's choice is STRATA_ATTN_CHUNK": the
  run-time read is SAGUARO_ATTN_PRE75 (qsa_decode_attn.cu:945, inside pre75_attn() :943); STRATA_ATTN_CHUNK is a
  compile-time macro (qsa_decode_attn.cu:981-988).

Neither is a run-time reader of an old-prefix env name, so the report's core claim (REPORT:97-106, "no run-time
reader of a MAYA_* or STRATA_* environment variable left") stands - my independent scan agrees: zero
getenv/environ reads of either prefix in the shipped C++/Python; the only literal MAYA_*/STRATA_* strings left in
shipped code are the on-disk tuning magics at the lines the report lists (src/prefill/hipblaslt_tuning.hpp:47,
engines/qfn/src/prefill/hipblaslt_tuning.hpp:53, engines/qfn/src/prefill/rocblas_tuning.hpp:52,
engines/qfn/include/strata/prefill/gemm_autotune.hpp:79, engines/qfn/strata_control/hipblaslt_tuning.py:39-42,
tools/hip/tune_hipblaslt.cpp:426), a #error message (src/core/device.cu:31) and test fixtures. Same disposition
the report gives the GLM comments (engine workstream, not a deletion batch's edit); suggested fix: add both to the
inventory's list, a one-line edit if the manager wants it (the report's own open-question-4 pattern).

### INFO-1 (escalated by the report, the manager's - not a finding against the coder): the test_setup_ling failure is pre-existing and unrelated

Re-run by me at HEAD: tools.test_setup_ling 38 tests, 37 OK, 1 FAIL - test_model_step_checks_the_sha256
(tools/test_setup_ling.py:310, "SystemExit not raised"), exactly as REPORT:207/:220-227 records. The failure is
necessarily pre-existing: `git diff 03991d8aa7..HEAD -- tools/test_setup_ling.py saguaro.py` is empty (both byte-
identical to the base), and the diff's only code change (tools/saguaro/rename_rules.py) is not imported by either
file. Root cause re-verified in code: sha256_checked's memory is keyed on (size, mtime_ns) (saguaro.py:4591,
:4597) and this host's filesystem gives consecutive rewrites of the same path an identical st_mtime_ns, so the
re-read is skipped. Batch A's open question 1, unchanged; the report escalates it correctly (REPORT:267-268).
The manager's call, as the report says.

### INFO-2 (escalated by the report, the manager's - not a finding against the coder): the internal family's 8 residue files keep two gates red

Re-run by me at HEAD: tools/saguaro/rename_upstream.py --check rc=1 (8 files would change: bench/card-138/ports.py,
docs/ARCH-NV-GATING.md, docs/MMVQ_IL_TABLE.md, docs/SETTINGS.md, docs/SM61-FP16-AUDIT.md,
include/maya/spec/suffix_drafter.hpp, src/ds4/ds4_arch_defaults.cpp, tools/qwen4/engram_check.py) and
tools/saguaro/rename_internal_maya.py --check rc=1 (the same 8 files) - the report's list, REPORT:176-179,
verbatim. tools.test_rename_upstream stands at 35/37 with exactly these two reds
(test_check_passes_over_the_worktree, test_internal_tool_check_passes_over_the_worktree). The two reds are
necessarily pre-existing at the base, not caused by 67e58852df: the diff only ADDS an exception entry (an
exception masks findings, it never adds any), and the eight files are untouched by the diff; the coder's
pre-fix baseline (scratch/evidence/item3-rename-upstream-check.txt, which I read) shows the upstream gate red at
the base on 9 files - these 8 plus the tuning test the fix excused. The 1.4 internal-rename pass's job, as the
report says (REPORT:180-186, :269-271).

### INFO-3 (unstated exclusion, no action owed): the report's 602-file scan count excludes the three ref/ scripts

REPORT:53 says "an all-pairs scan of the 602 tracked .py/.sh/.bat files"; the tree tracks 605 (my
`git ls-files` count) - the difference is exactly ref/glm.py, ref/ling.py, ref/load.py, and the dupscan outputs
(scratch/dupscan.txt, scratch/dupscan2.txt) carry zero ref/ hits. Consistent with ref/ being a separate P1 batch
(REPORT:277-279, open question 5, and ref/PLAN-migration.md P1 item 1), but the exclusion is not stated in the
report. No action owed.

## What was verified (beyond the report's own claims)

- **The diff and its mechanism.** tools/saguaro/rename_rules.py:345-355 adds one EXC_TEXT entry for
  engines/qfn/tests/prefill/tuning_header_arch_family_test.cpp with regex `(?:MAYA|STRATA)_HIPBLASLT_TUNING_V[0-9]+`
  (the MA/YA, ST/RATA split keeps the rule file's own source free of a contiguous literal; the file's comments do
  carry the literals, but SKIP_PATHS - rename_rules.py:385 - skips tools/saguaro/ for every family, so nothing
  self-flags). The entry is file-scoped (mask_exceptions rename_rules.py:364-373, exc_spans rename_env.py:292-293,
  in_spans :296-297): it masks only the tuning-magic tokens in that one test file, never another file's findings.
  The target file exists and carries the tokens at :10-11, :85-86, :107 (the V2 use that failed the gate at the
  base). The exception is the house mechanism (the M126 / L5 / INT-136C entries above it, rename_rules.py:340-344).
- **The gates, re-run live by me at HEAD.** rename_env.py --check: CHECK OK, rc=0 (was CHECK FAILED at the base -
  the coder's before/after evidence read: scratch/evidence/item3-rename-env-check{,-after}.txt; after: the V1/V2
  tokens report as "exception list" / "kept by the exception list", rename_upstream output line 3). The pin
  tools.test_rename_upstream.RealTree.test_env_check_does_not_see_the_test_module_fixture - the test the diff
  repairs - passes (re-run in isolation: OK). The whole module: Ran 37, 35 pass, the 2 reds are INFO-2.
- **The deletions are ancestors and the tree carries them.** af0bf398bc, 26454d1f32, abd7bbfa6b, 3e0ef5fd6c,
  d69389cfad, e0d4240e6e, be8aeed535 all verified `git merge-base --is-ancestor` of HEAD. af0bf398bc: deletes
  engines/qfn/metal/setup_mac.py (583 lines) + repoints the three comments (macos.yml, metal_repack.py, saguaro.py)
  - --stat matches REPORT:14-18; zero tracked setup_mac files at HEAD (my ls-files grep rc=1); the old file
  recovered from git history is byte-identical to the coder's saved copy (scratch/setup_mac_old.py, diff -q clean).
  26454d1f32: 783 deletions, the six outer mains + the CMake targets - matches REPORT:43-48; the six outer paths
  carry no tracked files and are gone from disk (my checks); engines/qfn's own same-named sources stay and are
  still built by the engine's CMake (engines/qfn/CMakeLists.txt:425-429, :630, :653-656 - verified, they build
  engines/qfn's own src/artifact, src/plan, src/core copies); strata-device stays as REPORT:47-48 says
  (CMakeLists.txt:753, selftest ctest :2190/:2192).
- **Item 1's replacement-path table is complete against the old file.** I pulled the old file from git history
  (af0bf398bc^:engines/qfn/metal/setup_mac.py) and walked its functions: mac checks / recommendation (main,
  mac_fit) -> REPORT table row 1-2 (saguaro.py check_pc/first_run_backend :1704, set_up_qfn_metal :12765 - both
  verified at the cited lines); packages (row 3: saguaro.py:51's step-3 docstring line, import setup as S at :95 -
  verified); metal-cpp/build_engine/fresh_build (rows 4/4b: metal_cpp_step :3752, METAL_CPP_URL/SHA256 :3748-3749,
  fresh_qfn_build :3267 - verified); download (row 5: qfn_files_step); prep/repack/experts (row 6: metal_repack.py,
  vision-qfn via build-vision-qfn, saguaro.py:6859/:10887); config/run-script/start (row 7: write_run_script
  :5691, start :7056, serve/server.py's engine_kind :32 - the old start's ":332 launched --engine strata server"
  verified at the old file's :332, the cmd line carrying "--engine", "strata"); build_vision and the repack locks
  (the last two rows). The nine-thing coverage the plan asks for holds.
- **Item 2's pairs are live on both sides.** Spot-verified: the engines-side gguf_writer.py is what
  engines/qfn/tools/iq_fixture.py:40 imports (the CMake iq_parity_fixtures step, engines/qfn/CMakeLists.txt:1367 -
  verified) and the tools-side copy is what tools/test_maya_own_quants.py:31 and tools/canonical_xcheck.py:42
  import (verified); qfn_gguf_reader.py is in saguaro.py's QFN_PACK_TOOLS (:800-801, verified) - the deliberate
  e0d4240e6e rename; the iq_pack pair is live on both sides (saguaro.py:10840 runs engines/qfn's, :5337 runs
  tools/ - both verified); the bench/card-1310 and bench/card-138 twins exist (verified). The 40 shared C++ target
  names are two projects testing their own kernel trees (REPORT:84-86) - consistent with what I saw at
  engines/qfn/CMakeLists.txt:425-429.
- **Item 3's enumeration holds.** My independent scan: zero getenv/environ reads of a MAYA_*/STRATA_* name in the
  shipped C++ (src/, include/, engines/qfn/src, engines/qfn/include, engines/qfn/metal/src) or Python (serve/,
  saguaro.py, setup.py) - the only same-line hits are the two comments NIT-1 names; include/maya/platform/saguaro_env.hpp:1-2
  reads SAGUARO_<name> "and only that (no bare DS4_* / HY4_* fallback)" (verified); env_alias.hpp and maya_names.py
  are gone (my ls-files check); the three shipped configs carry no MAYA_*/STRATA_* key (my grep rc=1 - REPORT:155-158);
  serve/server.py:3624-3629 legacy_env_names excludes the old names on purpose (docstring verified); the migration
  paths are rewrites, not fallbacks (migrate_env_names saguaro.py:14758, called at :6855 - verified; the engines
  read only SAGUARO_*); the CMake shims are build options (cmake/maya_old_names.cmake included at CMakeLists.txt:22
  and tools/vision/CMakeLists.txt:11 - verified; legacy-names.md's "retires with §8" at :340/:521 - verified); the
  stale GLM comments are at the cited lines (glmd_batch.hpp:52-53, :76, :90, :103, :164 - verified) including the
  f16_guard trio's "no definition or caller anywhere in the tree" (my tree-wide grep over .py/.cu/.cpp/.hpp/.cuh
  finds them only in the declaring header); glm_batch.hpp:116's stale name vs the real read at
  src/core/glm_prefill.cu:213 (getenv("SAGUARO_GLM_PREFILL_ATTN")) - verified; DIVERGENCE.md:795's stale
  "strata-plan stay" - verified as found.
- **Tests, re-run by me, one at a time, CPU-only** (CUDA_VISIBLE_DEVICES empty, TMPDIR=scratch, PATH with the
  scratch/bin/nvidia-smi stub exit-1 - my logs scratch/review_test_*.log, summary scratch/review_test_setup_summary.txt):
  all 22 tools/test_setup_* modules - Ran counts 4/38/6/29/45/14/5/128/16/19/37/76/14/38/9/37/219/8/110/11/25/10 =
  898 tests, 896 pass, 1 skip (test_setup_qfn), 1 fail (test_setup_ling, INFO-1) - every per-module count matching
  REPORT:203-218's table exactly; serve.test_legacy_env_warn 13 OK; tools.test_rename_upstream 35/37 (INFO-2). No
  GPU touched; no engine started; no nvidia-smi beyond the stub.
- **The review brief's standing checks.** No test file changed anywhere in the diff (nothing flipped from answered
  to refused, no assertion weakened - the diff is one rule-table entry + the report). serve/qfn_engine.py,
  serve/server.py, saguaro.py and every setup module byte-identical to the base (the diff touches only the two
  files); the extract tool (tools/saguaro/extract_qfn_engine.py) is absent - batch A deleted it, verified - so the
  generated-file rule never engaged. Nothing shipped imports rename_rules.py (my grep: only tools/saguaro/* and
  tools/test_rename_upstream.py, plus one saguaro.py comment at :3278), so feature-OFF behaviour is unchanged by
  construction and the EXC_TEXT entry cannot reach a shipped path. No locks, no threads, no stdout surface added
  (a data-table entry; the rename tools are single-threaded). git diff --check clean over the range. No secrets;
  the only absolute path in the report is the sanctioned venv python (REPORT:199, :246); no path outside the repo
  read, listed or written (my own run: relative paths only, temp files under scratch/).
- **Commit hygiene.** Two commits, one file each, named paths: 67e58852df (tools/saguaro/rename_rules.py),
  c2bc8dda77 (REPORT-p1-deletions-b.md); zero attribution lines over the range (my grep). PLAN-p1-deletions-b.md
  untracked past the shared exclude (git check-ignore verified); the report force-added past it - the house pattern
  (batch A's review a75078beab, the build-stamp review 1cd84c1bab).
- **Review lint.** tools/review_lint.py and plans/arch-next/SPEC-saguaro.md are not on this branch (verified
  absent; the spec is ref/SPEC-saguaro.md here). The lint was extracted from the sibling branch's 21a53df255 under
  scratch/review-lint/ and run on this review: OK, rc 0 (the house way - batch A's review did the same).

## Plan conformance

The plan names ref/PLAN-migration.md P1 item 1 (the A9 3.1 deletion batches) as its source; batch B's subjects
are setup_mac.py, duplicate dev utilities and legacy env fallbacks. No PLAN-UPDATE or RCA exists for this task
(none on disk, none tracked - verified), so the binding items are the plan's four numbered items. The coder left
nothing the plan asks undone; the residue analysis behind items 1-3 is evidence-backed and every leg re-verified
this pass.

| # | Plan item | Status |
|---|---|---|
| 1 | Delete setup_mac.py; show the replacement path for each thing it did | done - deletion at af0bf398bc (ancestor, merge-base verified; zero tracked setup_mac files at HEAD); replacement-path table REPORT §1 (REPORT:25-36), cross-checked by me function-by-function against the old file recovered from git history |
| 2 | Delete duplicate dev utilities; list pairs with evidence | done - the A9 duplicates at 26454d1f32 (ancestor, verified; 783 deletions, six outer mains, zero tracked files at the outer paths); the seven remaining pairs listed with evidence REPORT §2 (REPORT:53-91), every pair spot-verified live on both sides or a record; engines/qfn's own same-named targets kept by design |
| 3 | Remove legacy env fallbacks; list each; keep any a shipped config still uses and say so | done - alias machinery at abd7bbfa6b + 3e0ef5fd6c (ancestors, verified); zero run-time MAYA_*/STRATA_* env readers at HEAD (my independent scan); every remaining mapping listed with its keep-reason REPORT §3 (REPORT:108-153); shipped configs carry no old-prefix key (my grep rc=1) so none kept for that reason; the gate's false positive repaired at 67e58852df (EXC_TEXT entry, re-verified: rename_env --check CHECK OK, pin passing) |
| 4 | Grep evidence nothing shipped imports what was deleted; CPU tests touching setup pass; REPORT with "Rules checked"; no GPU | done - evidence scratch/evidence/item4-import-evidence.txt (read; zero imports of the deleted paths); the 22 tools/test_setup_* modules re-run by me one at a time CPU-only (898 tests: 896 pass, 1 skip, 1 fail - the fail pre-existing at the base and unrelated, INFO-1, the manager's call); serve.test_legacy_env_warn 13 OK and tools.test_rename_upstream 35/37 re-run by me; REPORT-p1-deletions-b.md carries "Rules checked" (§5, REPORT:238-258); no GPU owed (REPORT §6 stands - one dev-gate rule-table file changed; my runs were CPU-only with the stub) |

## GPU list owed to the manager

None. The batch changed one rename-tool rule table (a dev tool's exception list) plus the report; nothing in the
shipped build, setup, serve/ or tests differs in a way a card could see (REPORT §6 stands; my re-runs were
CPU-only with the nvidia-smi stub). The two pre-existing gate reds (INFO-2) and the test_setup_ling failure
(INFO-1) are CPU-side and already routed to the manager by the report's open questions 1-2.

Rules checked: none touched - the diff changes no DECIDED runtime rule of ref/SPEC-saguaro.md (no serve/, engines/
or setup behaviour differs; plans/arch-next/SPEC-saguaro.md is not on this branch, the spec read at
ref/SPEC-saguaro.md); VER-6's two review duties are carried by the Plan conformance table above and this line.

REVIEW-RESULT.md the only file written and committed (force-added past the shared info/exclude that names it, the
house way); no code edited, nothing else staged; no GPU, no engine, no nvidia-smi but the stub; no sub-agents; no
questions asked; relative paths only; no cd, no git stash, no git add -A; no attribution lines.