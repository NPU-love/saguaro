# REVIEW-RESULT - sm61-q8rows1-off (SAGUARO_SM75_Q8ROWS1 out of the sm_61 defaults)

**Verdict: MERGE-WITH-NITS**

Reviewed `git diff 2b171077577723fbc28b433e56eef9bb8546aaaa..HEAD` (base int-1311b / v1.3.11-rc1; HEAD c6493b7b5f,
four commits: 2bff4c713d step 1, e875b84f86 step 2, 6bac3bf328 step 3, c6493b7b5f the report) against
PLAN-sm61-q8rows1-off.md and REPORT-sm61-q8rows1-off.md. Every claim below re-verified first-hand against the tree
and the git history; the plan-named CPU tests were rebuilt and re-run by this reviewer (results below). No code was
edited; REVIEW-RESULT.md is the only file written and committed.

## Plan conformance (binding)

- **Item 1 - remove the SAGUARO_SM75_Q8ROWS1 row from the sm_61 table; fix the comments that say the sm_61 table
  sets it (nv_defaults.cpp ~93, native_mmvq.cu ~1299); SAGUARO_SM61_Q8ROWS1 / an explicit SAGUARO_SM75_Q8ROWS1=1
  must still turn it on** - **done** (commit 2bff4c713d). The sm_61 table is now 5 rows
  (engines/qfn/src/core/nv_defaults.cpp:76-109: PATTN_SM60, DENSE_F32, KQ_SPLIT, EXPERT_V2K, SM61_EXPERT_GRP; the
  removed row's place carries a comment recording the departure and the two opt-in routes, nv_defaults.cpp:97-101).
  The sm_75 table keeps its row (nv_defaults.cpp:51), sm_86 (nv_defaults.cpp:23-35) and sm_60 (nv_defaults.cpp:58-68)
  are untouched. The named comments are fixed: nv_defaults.cpp:87-94 (the family comment now says two rows and
  records the P40 A/B) and native_mmvq.cu:1299-1302 + the dev_class() inline comment at native_mmvq.cu:1327. The
  opt-in routes are intact and code-untouched: sm75_q8rows1_env() (native_mmvq.cu:1303), sm61_q8rows1_env() and its
  "saguaro q8rows1 sm61:" line (native_mmvq.cu:1305-1312), and dev_class()'s `major == 6 && (sm61_q8rows1_env() ||
  sm75_q8rows1_env())` gate (native_mmvq.cu:1326-1327) - the diff there is comment lines only. The header comment
  (engines/qfn/include/strata/core/nv_defaults.hpp:16-22) and the two docs/SETTINGS.md rows (:2521, :2531) were also
  fixed - disclosed as beyond the plan's literal file list (REPORT-sm61-q8rows1-off.md:71-72); they asserted the
  removed behaviour, so leaving them would ship stale docs.
- **Item 2 - update the tests/table checks that pin the sm_61 defaults (git grep the name in tools/ and
  engines/qfn/tests)** - **done** (commit e875b84f86). The reviewer's own `git grep -n "SM75_Q8ROWS1"` over the whole
  tree confirms the coder's finding: exactly two table pins existed, both updated -
  engines/qfn/src/core/nv_defaults_test.cpp:52-59 (size 6 -> 5, the expert-family check drops the row, a new
  `!has` check pins the row's absence) and :68 (the SAGUARO_SM61_DEFAULTS=1 re-read, 6 -> 5);
  engines/qfn/src/kernels/arch_kernel_map_test.cpp:122-123 (size pin 6 -> 5). serve/env_switches.py:1780 and
  tools/test_repeatable_switches.py:658 carry the switch name only in their switch lists - the switch still exists
  (dev_class reads it), so those are correctly untouched; tools/card_tests/p40_sweep.sh:125-127 describes the Turing
  table's row and the Pascal twin, both still true. The sm_75 pin (9 rows, row still there) is untouched
  (arch_kernel_map_test.cpp:124, nv_defaults_test.cpp:27-28).
- **Item 3 - CHANGELOG: one bullet in the 1.3.11 section, with the reporter's numbers (no names)** - **done**
  (commit 6bac3bf328). One bullet under "Saguaro 1.3.11 (unreleased)" (CHANGELOG.md:35-44), after the issue #16
  DENSE_F32 bullet: the numbers (+1.8 % code / +3.3 % file edit / +1.1 % prose / +1.4 % JSON writing, reads within
  about ±1 %) match the evidence ref/issue-16-comment-1217.md:23-29 exactly; "the reporter's A/B", no names.
- **Closing line - "CPU build + the touched tests only. REPORT-sm61-q8rows1-off.md untracked."** - the CPU build and
  the touched tests are done (this reviewer re-ran them, below). The report exists (c6493b7b5f) but is **committed,
  not untracked** - a disclosed deviation (REPORT-sm61-q8rows1-off.md:68-70): the run's instructions require the
  report committed, and it follows the tree's house way (the earlier reports were force-added past the shared
  info/exclude the same way - bc098bcf74, 1aebd21068). The prior review of this tree treated the same class of
  deviation as disclosed and manager-authorisable, not a missing or deferred item (4cc4fce4e6, on
  REPORT-int-1311b.md:88-90), so it is not FIX-FIRST here; the manager can overrule. The coder also ran
  tools/test_settings_doc.py and tools/check_hip_compat.py beyond "the touched tests only" - disclosed
  (REPORT-sm61-q8rows1-off.md:55-56); both check step-1 files the diff touches, neither is a full-suite run.

No required item is missing or deferred; nothing was answered -> refused (both table tests still answer, and pass);
no assertion was weakened (the new `!has` check plus the size pin make the absence check airtight - see below).

## Findings by severity

### Nits (non-blocking)

- **N1 (comment-only, trivial)** - engines/qfn/src/core/nv_defaults.cpp:92-94: "writing neutral (+0.0 to +1.3 % with
  the switch off)" - the evidence table (ref/issue-16-comment-1217.md:24-25) has EXPERT_V2K=0 at -0.2 % on JSON, so
  the true range across the two kept switches is -0.2 to +1.3 %. The operative word "neutral" is the evidence's own
  (ref/issue-16-comment-1217.md:29) and the CHANGELOG bullet says only "neutral on writing" (CHANGELOG.md:41), so
  this is one comment endpoint off by 0.2 points; no behaviour, test or doc consequence.

### Observations (not findings against this diff)

- **O1** - pre-existing stale descriptions of the sm_61 table elsewhere in the tree, untouched by this diff and not
  claiming it sets SAGUARO_SM75_Q8ROWS1 (so outside the plan's comment-fix sites): docs/ARCH-NV-GATING.md:88-89
  ("holds the two measured rows"), docs/DIVERGENCE.md:606-608 ("holds two rows"),
  docs/design/arch14/arch14-kernel-libs.md:105 ("empty until a P40 sweep"). All stale since 1.3.10 added the expert
  family and SM61_EXPERT_GRP; a docs pass for whoever next touches them.
- **O2** - the report's open questions are honest and correct: the A/B measured Q8_0 only
  (ref/issue-16-comment-1217.md:29 "I haven't checked other quants"), and an explicit SAGUARO_SM75_Q8ROWS1=1 on
  sm_6x prints no engine log line of its own (only SAGUARO_SM61_Q8ROWS1 prints - native_mmvq.cu:1305-1312), which
  makes that opt-in route harder to confirm from a log alone. Both pre-existing, both disclosed.

## Checks the brief names (all verified first-hand)

- **Correctness** - the change is one table row removed plus comments; the table initializer is well-formed
  (nv_defaults.cpp:76-109), both test binaries build clean under -Wall -Wextra -Werror and pass, and the printed
  tables confirm the five-row sm_61 set and the untouched nine-row sm_75 set
  (scratch/review/arch_kernel_map_test.log:15,33). No correctness bug found.
- **Behaviour with the feature OFF / unchanged paths byte-identical** - the only behaviour change is the intended
  one: on an sm_61 card, SAGUARO_SM75_Q8ROWS1 is no longer auto-set, so the dense Q8_0 one-row GEMV rule no longer
  fires by default on a P40 unless the user opts in (the requested 1.3.11 fix, evidence ref/issue-16-comment-1217.md).
  Every other path is byte-identical: the diff touches only the `mj == 6 && mn == 1` block's row and comments,
  dev_class()'s code is untouched (native_mmvq.cu:1324-1329), apply_nv_defaults still skips a user-set switch and
  uses setenv overwrite=0 (nv_defaults.cpp:114-124), and the sm_75 / sm_86 / sm_60 tables are unchanged.
- **Locks, threads, stdout interleaving** - none added. nv_default_env() is a pure function (nv_defaults.cpp:18-112);
  the tests are single-threaded; arch_kernel_map_test's child-process re-exec pattern is pre-existing and untouched.
- **Generated file** - serve/qfn_engine.py and engines/qfn/serve/server.py are untouched (`git diff base..HEAD --
  serve/` is empty); the generator tools/saguaro/extract_qfn_engine.py is absent from this tree
  (docs/DIVERGENCE.md:716-718: removed, serve/qfn_engine.py is the source), so the generator rule is moot and was
  honoured - no serve-side code was needed for this change.
- **Tests really exercise the change** - yes. nv_defaults_test pins the five-row set (size + each row,
  nv_defaults_test.cpp:52-60), the row's absence (:58-59), and the SAGUARO_SM61_DEFAULTS=1 re-read (:68);
  arch_kernel_map_test pins size 5 in all four environment scenarios (default / q8il / off / envrow,
  arch_kernel_map_test.cpp:122-123) and prints the tables. The `!has(t61, "SAGUARO_SM75_Q8ROWS1", "1")` check
  matches key+value (nv_defaults_test.cpp:16-20), so on its own a row with a different value would slip - but the
  size==5 pin plus the five individual row pins determine the set completely, so the absence check is airtight in
  context. No weakened assertion, no answered -> refused.
- **No paths outside the repo, no secrets** - the diff's only citations are in-repo (ref/issue-16-comment-1217.md is
  in the tree and matches the CHANGELOG's numbers); no absolute paths, no keys or tokens anywhere in the diff.
- **Commits** - one commit per numbered step with descriptive messages; no Co-Authored-By / Claude-Session /
  Assisted-by lines in any of the four (`git log --format=%B base..HEAD | grep -ci` = 0).

## Tests this reviewer ran (CPU-only, plan-named, one at a time; no GPU, no engine, no CUDA/HIP binary, no nvidia-smi)

Built with the CMake targets' own source sets (`c++ -std=c++20 -O2 -Wall -Wextra -Werror
-Iengines/qfn/include`), binaries and logs under scratch/review/:
- `scratch/review/nv_defaults_test` (nv_defaults_test.cpp + nv_defaults.cpp): **OK, rc=0**
  (scratch/review/nv_defaults_test.log).
- `scratch/review/arch_kernel_map_test` (+ nv_defaults.cpp): **OK, rc=0**, all four scenarios; the printed sm_61
  nv-defaults line shows the five rows without SM75_Q8ROWS1, the sm_75 line still has it
  (scratch/review/arch_kernel_map_test.log:15,33).
- `tools/test_settings_doc.py`: **5 tests OK, rc=0** (covers the two edited docs/SETTINGS.md rows).
- `tools/check_hip_compat.py`: **rc=0** (covers the comment-only native_mmvq.cu edit).

## GPU work left to the manager (nothing GPU was run here)

1. The confirming A/B on a P40 (REPORT-sm61-q8rows1-off.md:76-77): 2x P40, Qwen4 Q8_0, defaults vs 1.3.11-rc1 -
   expect writing +1.1 to +3.3 %, reads within ~±1 %, identical text.
2. The opt-in routes on a P40 (REPORT:78-81): `SAGUARO_SM61_Q8ROWS1=1` still takes the rule and still prints
   `saguaro q8rows1 sm61:` (p40_sweep.sh's identity gate keys on that line); an explicit `SAGUARO_SM75_Q8ROWS1=1`
   still takes the rule on sm_6x but prints no engine line of its own (pre-existing, O2).
3. T4 unchanged (optional; the CPU tests already pin the sm_75 table): `SAGUARO_SM75_STACK`'s table still sets
   `SAGUARO_SM75_Q8ROWS1=1` (nv_defaults.cpp:51, pinned by nv_defaults_test.cpp:27).
4. Other quants on a P40 (unmeasured in the evidence): the same writing A/B on UD-Q4_K_XL / UD-Q6_K.

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md is absent from this worktree; tools/review_lint.py is
absent too, so it could not be run - the required line is written here regardless).

REVIEW-RESULT.md is the only file written and committed (named path, no git add -A); no code edited; relative paths
only; no cd, no git stash, no pkill -f/pgrep -f; no sub-agents; no questions asked; scratch only under scratch/;
no Co-Authored-By / Claude-Session / Assisted-by lines.