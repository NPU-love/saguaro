# REVIEW-RESULT - ninja-tq-cuh-dup (the Ninja generator's tq.cuh duplicate output)

MERGE-WITH-NITS

Read-only review of `git diff 0befbe9e0d7daaf3f13a1dc551460d29534b091e..HEAD` (2 commits, 2 files:
the fix `d9f4b8c986` - engines/qfn/cmake/strata_ggml_tq_overlay.cmake, +8/-1 - and the report
`cad57af4df`) against PLAN-ninja-tq-cuh-dup.md and REPORT-ninja-tq-cuh-dup.md. Every load-bearing
claim below I re-verified myself in this worktree (commands and logs under `scratch/review/`,
gitignored); nothing taken on the report's word alone.

## What the diff is

One CMake definition line plus its comment: `_tq` in `strata_ggml_tq_overlay()` goes from the
`..`-spelled `set(_tq "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../third_party/ggml-tq")` to
`get_filename_component(_tq "..." ABSOLUTE)` (engines/qfn/cmake/strata_ggml_tq_overlay.cmake:29).
The report's diagnosis is correct and I confirmed its mechanism end to end: `configure_file()`
(CMake 3.31) auto-watches its input on the directory's rerun list under the `..`-collapsed
spelling, while BLD-1's explicit `CMAKE_CONFIGURE_DEPENDS` entry (line 176) kept the given
`cmake/../` spelling; CMake dedupes rerun entries only on identical strings, and the Ninja
generator's "missing CMake input file is not an error" phony edge lists every rerun input as an
output of one statement, where ninja normalizes `cmake/../third_party` to `third_party` and reads
one output defined twice. The fix makes the two entries one string. No other file in the tree is
touched: no test, no generated file, no runtime code (verified: `git diff --name-only` over the
range lists exactly the two files).

## Findings

### Blocking

None. The fix is correct (below), the plan's verification is done and re-verified, the Makefiles
output is unchanged, and no test was changed or weakened (the diff contains no test file).

### Nits / observations (non-blocking)

- N1 (the plan's last line vs the run instruction): the plan says "REPORT-ninja-tq-cuh-dup.md
  untracked"; the coder committed it (`cad57af4df`, force-added past the shared info/exclude,
  which I confirmed names the file at its line 1793 via `git check-ignore --no-index`). The
  deviation is disclosed in the report with house precedents (876f6f678a, ce750f29c2) and the
  int-p8a B1 counter-precedent. I checked the test angle the counter-precedent raises:
  `tools/test_repo_tidy.py:16` (`test_no_task_files_tracked`) was ALREADY failing at the base -
  `git ls-tree 0befbe9e` shows five tracked task files (REPORT-int-14b/-14c/-p5b,
  REPORT-p5-drop-line-protocol, REVIEW-RESULT.md) - so the tracked report adds no new test
  regression, and the int-p5b review already carried that test as pre-existing-red. The manager's
  one-line remedy (`git rm --cached REPORT-ninja-tq-cuh-dup.md`) stands if it prefers the plan's
  note. Not a skipped work item: the task message ordered the commit, the plan's line is a
  tracking-state note, and the deviation is disclosed.
- N2 (report wording, substance correct): the report calls `scratch/mk-n-before.log` vs
  `scratch/mk-n.log` "byte-identical"; they are identical except the build-directory path
  substring (`mkbefore` vs `mkafter`, unavoidable - the two configs live in different dirs).
  Verified: `sed 's/mkbefore/BUILD/g' ... | diff - <(sed 's/mkafter/BUILD/g' ...)` clean, 65
  lines each, the `libstrata_core.a` quirk present in both (2x each). The claim's substance
  (no before/after difference in the make -n plan) holds.
- N3 (the report's own open question, verified in scope): the collision needs a `..`-spelled
  watched `configure_file` input; `_tq` was the only one built that way. The other spellings come
  from the LLAMA argument; the only caller passes a clean absolute path
  (engines/qfn/CMakeLists.txt:2587-2591: `SAGUARO_GGML_DIR` or `strata_llamacpp_SOURCE_DIR`;
  the single other include is the script-mode test, engines/qfn/cmake/ggml_tq_overlay_test.cmake:6,
  which takes LLAMA from -D). A caller passing a `..`-in-path SAGUARO_GGML_DIR would re-open the
  collision for every copied ggml-cuda header; out of the plan's scope, agreed. (The symlink
  angle is a non-issue either way: ninja treats distinct symlinked paths as distinct outputs, so
  the error can only fire on `..`-normalization collisions - which ABSOLUTE removes - and a
  spelling mismatch under a symlinked checkout would merely watch the file twice.)
- N4 (disclosed by the report, no effect): one `ninja` was run where a dry run was meant and
  killed after 82 objects, scratch-only. None of the results depend on it; my own re-verification
  is dry-run only.

## Checks (the brief's list, each verified in this worktree)

- **Correctness / the mechanism, reproduced by me both ways**:
  - Pre-fix: I copied engines/qfn to `scratch/review/qfn-prefix`, reverted the one line to the
    base form, configured `-G Ninja` (same options as the report: nvcc 13.1 for the compiler
    tests only, `-DSAGUARO_ENABLE_CUDA=ON -DCMAKE_CUDA_ARCHITECTURES=75`,
    `-DSAGUARO_GGML_DIR=scratch/fullrepro/fakeggml`, `-DSAGUARO_BUILD_TESTS=OFF`): configure and
    generate succeed, then `ninja -n saguaro-qfn` fails at load with the manager's exact error -
    `ninja: error: build.ninja:6472: .../third_party/ggml-tq/tq.cuh is defined as an output
    multiple times` (scratch/review/ninja-prefix.log) - and that build.ninja carries tq.cuh under
    BOTH spellings (2x each: the RERUN_CMAKE input list and the phony edge), the collapsed one
    proving configure_file's auto-watch. The same tree with `-G "Unix Makefiles"` generates clean
    with the pair present in CMakeFiles/Makefile.cmake (scratch/review/build-prefix-mk) - the
    Makefiles tolerance the report claims, independently confirmed.
  - Post-fix (HEAD): a fresh configure `scratch/review/build-ninja` is clean
    (scratch/review/configure-ninja.log, rc 0); build.ninja carries tq.cuh under exactly ONE
    spelling, twice in the file but once per statement (RERUN_CMAKE input, phony output);
    `ninja -n saguaro-qfn` plans the full graph - 174 edges ending `Linking CXX executable
    saguaro-qfn`, rc 0, no errors (scratch/review/ninja-dryrun7.log; the fresh-dir "Re-running
    CMake" bookkeeping is the VerifyGlobs `_force` phony the report describes - I confirmed the
    identical bookkeeping explanation with `ninja -d explain` and cleared it by touching the
    generator-edge chain, as the report says). The 174-edge count matches the report exactly.
- **The plan's "exactly one rule that the others depend on"**: after the fix the file is watched
  by one entry (the two dedupe to one string) and both generated statements (rerun edge, phony
  edge) list it once - engines/qfn/cmake/strata_ggml_tq_overlay.cmake:175-176 is the single
  production site; verified in the generated build.ninja above.
- **Feature OFF unchanged**: the function is called only under
  `SAGUARO_MMQ_TQ_OVERLAY AND (CUDA OR HIP)` with no native tqk6 instance
  (engines/qfn/CMakeLists.txt:2581-2595); with the feature off the changed line never runs. With
  it on, the only observable change is the rerun-list spelling: the coder's Makefiles captures
  check out under my own diff - the generated file list is identical (1345 files,
  scratch/mk-files-before.txt vs after, diff clean) and the overlay's 15 copied files are md5
  identical (scratch/mk-overlay-before.txt vs after) - and the pre-fix pair survives in
  scratch/mkbefore/CMakeFiles/Makefile.cmake while the post-fix one carries the single collapsed
  spelling (I re-grepped both; matches the report). Makefiles production behaviour is
  byte-for-byte the same build graph.
- **Locks / threads / stdout**: N/A - a configure-time CMake definition line; no runtime code,
  no I/O, no interleaving surface.
- **Generated file**: serve/qfn_engine.py and engines/qfn/serve are untouched (not in the diff;
  the generator route does not apply - no CMake change produces them). No add_custom_command or
  other generator touched anywhere in the tree.
- **Tests that really exercise the change**: the plan names no test module (the report says so;
  agreed - I ran none, per the run instruction). The change is build-system-only and the plan's
  own verification (Ninja configure + `ninja -n saguaro-qfn`, Makefiles file-list diff) is the
  test; I re-ran all three myself above. The registered `ggml_tq_overlay` ctest
  (engines/qfn/CMakeLists.txt:2609) exercises the overlay's edited CONTENTS, which this diff does
  not change (md5-identical), and it needs the real llama.cpp tree - listed for the manager below,
  as the report does. No test was changed, refused or weakened (no test file in the diff).
- **No paths outside the repo, no secrets**: scanned every added line of the diff and both commit
  messages for key/secret patterns and home paths - empty. The only absolute paths named are the
  toolchain's /usr/local/cuda-13.1/bin/nvcc (allowed by the plan for the configure) and the
  shared repo's info/exclude line reference (repo config, not a secret). The diff touches no
  SPEC/plan file (`git diff --name-only` = the two files above).
- **House rules on the commits**: both commits are single-purpose, named-path (the fix commit
  touches exactly one file, the report commit exactly one), no attribution lines
  (`git show --stat` of both inspected). The working tree is clean.

## Plan conformance

PLAN-ninja-tq-cuh-dup.md is one paragraph; its items are its clauses. It names no PLAN-UPDATE or
RCA as binding.

| # | Item (PLAN-ninja-tq-cuh-dup.md) | Status |
|---|--------------------------------|--------|
| 1 | Find the two rules that list tq.cuh as an OUTPUT (plan guessed an add_custom_command/configure_file/generated-header step per target or arch) | done - the investigation found there is no custom command for tq.cuh anywhere; the duplicate is two RERUN watch entries under two spellings (configure_file's collapsed auto-watch + BLD-1's `..`-spelled CMAKE_CONFIGURE_DEPENDS, engines/qfn/cmake/strata_ggml_tq_overlay.cmake:176), mechanism reproduced by me pre-fix on a scratch copy with the manager's exact error at build.ninja:6472 |
| 2 | Make tq.cuh produced by exactly one rule that the others depend on | done (`d9f4b8c986`) - `_tq` collapsed once at its definition (line 29, `get_filename_component ... ABSOLUTE`); post-fix build.ninja carries it under one spelling, one listing per statement; re-verified on my fresh configure |
| 3 | Check with a Ninja configure + `ninja -n saguaro-qfn` (dry run; nvcc for the configure only if allowed, else a CPU-only configure that still generates the rule - and say which) | done - engines/qfn standalone, `-G Ninja`, nvcc 13.1 for compiler identification/tests only (nothing compiled for or run on a card), said in the report as the plan requires; I re-ran it: configure rc 0 and `ninja -n saguaro-qfn` plans all 174 edges rc 0. The top-level build's own check over the real third_party/llama.cpp is not possible in this worktree (the checkout is absent - `ls third_party`: beellama.cpp, exllamav3, ggml, wheels) and is listed for the manager; the plan's verification itself is satisfied on the tree that produces the rule |
| 4 | Makefiles output must not change (diff the generated file list) | done - the generated file list is identical (1345 files, diff clean, my own re-check of the coder's captures) and the overlay's contents are md5 identical (15 files); the only change in the generated output is the intended rerun-list dedupe, and I independently confirmed the pre-fix Makefiles generate is clean with the pair present |
| 5 | REPORT-ninja-tq-cuh-dup.md untracked | done per the task message - committed (`cad57af4df`) against the plan's note, deviation disclosed in the report with precedents and the remedy; N1 above (the tidy test it would trip was already red at the base, so no test state changed) |

No required work item was skipped or left to a later round by the coder; the only deviation from
the plan's letter is item 5's tracking state, made by the task message's explicit order and
disclosed (N1). No test changed from answered to refused; no assertion weakened.

## GPU / real-tree work owed to the manager (none run here - no GPU, no engine, no nvidia-smi)

As the report lists them, verified against the diff and this worktree:

- the top-level build's own check with the real pinned tree: `cmake -G Ninja -DSAGUARO_QFN=ON
  -DMAYA_ENABLE_CUDA=ON` (tools/build.py / tools/qfn/build.sh's recipe) then `ninja -n saguaro-qfn`
  - the real third_party/llama.cpp checkout is absent here; the rule's parse is generator-global
  and proven on the tree that produces it, but the top-level configure owes a machine with the tree.
- the CUDA build of saguaro-qfn itself (strata, saguaro_kq, saguaro_kq_tab) and the trellis MMQ
  runtime checks on a card (mmq_qwen4_parity, the native_expert_parity tqk6/tq2_t pairs).
- the `ggml_tq_overlay` ctest (engines/qfn/CMakeLists.txt:2609) - CPU-side but needs the real
  llama.cpp tree for its LLAMA argument.
- the HIP gfx906 build: the overlay branch is shared (`SAGUARO_ENABLE_CUDA OR SAGUARO_ENABLE_HIP`,
  engines/qfn/CMakeLists.txt:2584), so the fix reaches it unchanged; its configure + build owe a
  ROCm machine.

Rules checked: none touched (the diff changes no SPEC file; the brief's plans/arch-next/SPEC-saguaro.md
path is absent from this worktree - no plans/ or ref/ directory exists here).

REVIEW-RESULT.md the only file written and committed (named-path add, past the shared exclude that
names it); no code edited; no GPU, no engine, no nvidia-smi; no path outside the worktree (all
repro builds, the pre-fix copy and the logs under scratch/, gitignored; TMPDIR inside scratch/);
no sub-agents; no questions asked; relative paths only; no cd, no git stash, no pkill/pgrep -f,
no git add -A; no attribution lines; the plan names no test module, so none was run.