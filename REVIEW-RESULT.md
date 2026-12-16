VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT - p1-deletions-a (PLAN-p1-deletions-a.md, batch A of P1 item 1)

Read-only review of `git diff 03991d8aa7..HEAD` (HEAD 739bdfb546; two commits - 5bbe28b62f step 2,
739bdfb546 step 4's report; 5 files, +171/-11: three ROADMAP files, one serve test docstring, the report)
against PLAN-p1-deletions-a.md and REPORT-p1-deletions-a.md. Every claim in the report was re-verified in
this pass, independently; the plan's named CPU test modules were re-run one at a time. No code edited, no
GPU, no engine, no nvidia-smi but the scratch/bin stub (exit 1).

## The report's claims, re-verified

- Ancestry: c767158e3b (the dsv41 deletion) and 3b064de7d9 (the engines/qfn/serve + extract tool deletion)
  are both ancestors of HEAD (`git merge-base --is-ancestor`, rc 0 each), as the report claims. Their
  --stat output matches the report's description: c767158e3b removes engines/qfn's src/dsv41,
  include/strata/dsv41, tests/dsv41, third_party/project-maya, the SAGUARO_BUILD_DSV41 option and its
  blocks, and the -DSAGUARO_BUILD_DSV41=ON from the top CMakeLists.txt, tools/qfn/build_hip.sh and
  .github/workflows/windows.yml; 3b064de7d9 removes engines/qfn/serve (incl. test_family_name.py),
  tools/saguaro/extract_qfn_engine.py and tools/run_qfn_serve_tests.py.
- Absence: `git ls-files | grep -i "dsv41\|qfn/serve\|extract_qfn"` - zero tracked files; the three dead
  paths do not exist on disk (ls: No such file).
- dsv41 sweep: `grep -rni dsv41` over CMakeLists.txt, setup.py, setup.sh, saguaro.sh, saguaro.py, cmake/,
  engines/qfn/CMakeLists.txt, engines/qfn/cmake/, .github/, tools/qfn/, tools/build.py - rc=1, zero
  matches (every path exists). No SAGUARO_BUILD_DSV41 / strata-dsv41 anywhere in build or setup.
- Dead-path references: tree-wide grep for "engines/qfn/serve", "engines.qfn.serve", "extract_qfn_engine",
  "run_qfn_serve_tests" (scratch/, .git/, ref/ excluded) - only the past-tense records the report names
  (docs/SETTINGS.md:2665, docs/DIVERGENCE.md:671 and :719, INT-136-LIST.md:376) plus the two new "was
  deleted with Strata's server" notes (ROADMAP-q38-27b.md:72-73, ROADMAP-qwen38-27b.md:311-312). One
  false positive of my wider pattern (tools/card_tests/p40_sweep.sh:107, "engines/qfn serves both models")
  is about the live engine, not the deleted tree.
- The four fixed files: ROADMAP-q36.md:127-129 now states the current rule (serve changes go into
  serve/qfn_engine.py, hand-maintained since a9-deletions-2), matching docs/DIVERGENCE.md:671 ("hand-
  maintained; the generator and engines/qfn/serve are gone", serve + web item 1) and that commit's own
  history; ROADMAP-q36.md:145 and ROADMAP-q38-27b.md:32 now name serve/test_qfn_q36_config.py, which
  exists and pins parallel -> --batch N and vision -> --vision (serve/test_qfn_q36_config.py:2,:34-42);
  both test_family_name.py mentions record the deletion and point any future family-refusal test beside
  serve/qfn_engine.py - and the C++ model_family_test both steps name exists
  (engines/qfn/tests/core/model_family_test.cpp), while engines/qfn/serve/test_family_name.py really was
  deleted by 3b064de7d9 (31 lines, verified in its --stat). serve/test_qfn_session_tmp_clean.py:1,9 -
  docstring-only change (both lines inside the module docstring, lines 1-10), now the module's own name
  and the house run command, matching test_qfn_admit_order.py:4.
- The report's own hygiene claims hold: named-path commits (5bbe28b62f's --stat is exactly the four files
  above), no attribution trailers (grep over the range: none), git diff --check clean, PLAN-p1-deletions-a.md
  untracked past the shared exclude and the report tracked past it (git ls-files / status verified - the
  house pattern).

## The plan's named CPU tests, re-run one at a time (CPU-only, TMPDIR=scratch, the nvidia-smi stub exit 1)

All 22 tools/test_setup_*.py modules, one at a time, with the sanctioned venv python: every module's count
matches the report's table exactly (all_gpus 4, amd 38, buildlog 6, clangcl 29, dash 45, data_folder 14,
download 5, ds4 128, engine_env 16, find_models 19, hy4 37, ik2 76, intel 14, ling 38, memlock 9, mm3 37,
qfn 219 + 1 skip, quant_choices 8, qwen4 110, server_settings 11, tui 25, vswhere 10). Logs under
scratch/evidence-review/ (the coder's own scratch/evidence/ is ephemeral by the house pattern; everything
in it was reproduced here). 898 tests: 896 pass, 1 skip, 1 fail.

The one failure is tools/test_setup_ling.py's Steps.test_model_step_checks_the_sha256 (:302-311), exactly
as the report says, and it is pre-existing and unrelated to this batch: the diff does not touch
tools/test_setup_ling.py or saguaro.py (git diff over the range for both files is empty, so the failure
stands identically at the base commit); it fails on an isolated re-run (deterministic on this host); and
the root cause checks out in code - sha256_checked (saguaro.py:4585-4601) remembers a matched file by
(size, mtime_ns) and skips the re-read until either changes, and a probe here confirms two consecutive
rewrites of the same path yield an identical st_mtime_ns on this filesystem, so the remembered entry
matches and the mismatched second write is never re-checked. A fix touches shipped setup code or the
test's filesystem assumption - outside a deletion batch and outside P1's "no behaviour change"; the
report's escalation (open question 1) is the right disposition, the manager's call. This is not a test
changed from answered to refused: the batch never touched the module.

serve.test_qfn_session_tmp_clean - the one edited module - re-run: 8 tests OK (the report's claim holds;
the ResourceWarning in its /proc-fd test is pre-existing and unrelated).

## The brief's checks

- Correctness bugs: none. The diff is three ROADMAP files (planning text), one test docstring and the
  report; no code path, no import, no assertion changes. The new text is accurate - each claim above was
  verified against the tree and the git history.
- Behaviour with the feature OFF unchanged: vacuously - no switch, no code; the only .py change is a
  docstring (serve/test_qfn_session_tmp_clean.py:1,9, inside the module docstring), so every runtime path
  is byte-identical.
- Locks / threads / stdout interleaving: no code changed; nothing new to acquire or print.
- The generated file: serve/qfn_engine.py untouched (not in the diff), as is serve/server.py; the extract
  tool that generated it is gone (3b064de7d9), so the old "edit engines/qfn/serve/server.py and re-extract"
  rule is unactionable - the ROADMAP now states today's rule (hand-maintained serve/qfn_engine.py),
  matching docs/DIVERGENCE.md.
- Tests that really exercise the change: the change is docs + a docstring; the edited module's own suite
  re-runs green (8 OK) above. No test changed from answered to refused and no assertion was weakened -
  the only test file in the diff swaps two docstring lines for two (hunk verified).
- Paths and secrets: no path outside the repo in the diff (the only absolute path in the batch's records
  is the sanctioned venv python); no secrets (grep over the changed files: no key/token/password material).

## Plan conformance

PLAN-p1-deletions-a.md names no PLAN-UPDATE or RCA as binding; its scope line points at ref/PLAN-migration.md
P1 item 1, whose batch list ("dsv41, engines/qfn/serve + the extract tool, setup_mac.py, duplicate dev
utilities, ref/, the ggml duplicate, legacy env fallbacks") the local plan restates faithfully for batch A.

| # | Item (PLAN-p1-deletions-a.md) | Status | Evidence |
|---|---|---|---|
| 1 | Delete the retired dsv41 engine tree and every build/setup reference to it | done - the deletion is c767158e3b, an ancestor of HEAD (merge-base verified); no build/setup reference remains, so the batch owed no change | This review re-ran the evidence: zero tracked files under the dead paths; `grep -rni dsv41` over the whole build/setup surface rc=1 (above) |
| 2 | Delete engines/qfn/serve and the extract tool that generated it, with their references | done - the deletion is 3b064de7d9 (ancestor; server tree, extract tool, runner and test_family_name.py all verified gone there); the live references it left were fixed at 5bbe28b62f and re-verified above; the ref/ dated notes' stale mentions belong to the ref/ batch (INFO-1) | 5bbe28b62f's four files read at the cited lines; tree-wide grep leaves only past-tense records |
| 3 | Show for each deletion that nothing in the shipped build, setup, serve/ or tests imports it (grep evidence) and that the CPU test suites that touch setup still pass | done - grep evidence reproduced; the 22 tools/test_setup_* modules re-run one at a time CPU-only here, every count matching the report; the single failure is pre-existing, environmental and untouched by this diff (saguaro.py and the test byte-identical to the base; root cause verified in code and probed) | This review's re-runs (scratch/evidence-review/); the failure disposition is the report's open question 1, correctly escalated |
| 4 | REPORT-p1-deletions-a.md: files deleted, references removed, evidence, "Rules checked". No GPU. | done - 739bdfb546; the report carries all four (sections 2, 3, the evidence in 2-3, the rules-checked line in 5) and no GPU run | REPORT-p1-deletions-a.md read in full; its claims re-verified as above |

## Findings (by severity)

NIT-1 - four sibling test modules still carry the pre-rename module name in their docstring's first line,
the same pattern this batch fixed in serve/test_qfn_session_tmp_clean.py:1: serve/test_qfn_admit_order.py:1
("serve/test_admit_order.py"), serve/test_qfn_engine_stats.py:1 ("serve/test_engine_stats.py"),
serve/test_qfn_q36_config.py:1 ("serve/test_q36_config.py"), serve/test_qfn_slot_alloc.py:1
("serve/test_slot_alloc.py"). Docstring-only and harmless - each carries the correct house run command
(e.g. serve/test_qfn_admit_order.py:4) and none names a deleted path or the deleted runner - but the batch
set the precedent and stopped one file short of the set. A one-line sweep each, or an explicit "kept as
the original test's label" note, if the manager wants the set consistent.

NIT-2 - REPORT-p1-deletions-a.md:108's summary "898 tests: 897 pass, 1 skip, 1 fail" is arithmetically
inconsistent (897 + 1 + 1 = 899): the report's own table sums to 898, and this review's re-run gives 896
pass + 1 skip + 1 fail = 898. The per-module table is correct (every count re-verified above); only the
summary line is off by one. Commit 739bdfb546's message repeats "897 pass".

NIT-3 - REPORT-p1-deletions-a.md:41 lists the historical dsv41 mentions as "ROADMAP-polystrata.md:60,216",
but the file also names dsv41 at :59 (the same sentence's first line) and :253 (the DeepSeek V4 Flash
bullet). The substance is unchanged - all four lines are the historical roadmap's planning text, not build
or setup references - but the enumeration is incomplete.

INFO-1 - ref/'s dated evidence notes keep pre-deletion references: ref/q36-notes.md:118 names
engines/qfn/serve/test_q36_config.py, and ref/q38-dense-notes.md:71,:91,:93-94,:152 name the old test
paths, with :93-94 still describing serve/qfn_engine.py in the present tense as "GENERATED from
engines/qfn/serve/server.py". The report's sweep excluded ref/ and says so (REPORT-p1-deletions-a.md:80-82),
ref/ is a separate P1 batch - a wholesale deletion target per ref/PLAN-migration.md:122, disclosed at
REPORT-p1-deletions-a.md:156-158 - and both notes are dated snapshots compiled 12-02, three days before
the 12-05 deletion (3b064de7d9). Leaving them is defensible as historical record; the ref/ batch (or the
manager) should confirm they are swept or deleted with it. Not a plan gap for this batch.

## Open questions for the manager (the report's, confirmed by this review)

1. The pre-existing test_setup_ling sha256 failure (REPORT open question 1): root cause verified here
   (saguaro.py:4585-4601 vs tools/test_setup_ling.py:302-311, plus the mtime probe); the fix touches
   shipped setup code or the test - the manager's call, as the report says.
2. The three historical dsv41 mentions left in place (REPORT open question 2): this review agrees leaving
   them is correct - none is a build/setup reference (ROADMAP-polystrata.md is planning history,
   tools/saguaro/rename_rules.py:160's dead rule matches nothing in the tree, tq_computed.hpp:8 cites a
   study). A stricter sweep is optional, one line each.
3. INFO-1's ref/ notes for the ref/ batch.

## GPU owed to the manager

None. The batch changed planning text and one test docstring; nothing in the shipped build, setup, serve/
or tests differs in a way a card could see (the report's section 6 stands).

Rules checked: none touched - the diff is planning text and one test docstring, so no SPEC rule's behaviour surface is touched; VER-6 (the review-process rule) is satisfied by this file's verdict line, conformance table and this line.

REVIEW-RESULT.md the only file written and committed (named path; it is tracked from the base, the house
pattern); no code edited, nothing else staged; no GPU, no engine, no nvidia-smi but the scratch/bin stub;
no sub-agents; no questions asked; relative paths only (the sanctioned venv python the one absolute);
scratch/ (the stub, the re-run logs, the lint copy taken from the sibling branch's 21a53df255) stays out;
no cd, no git stash, no git add -A; no attribution lines.