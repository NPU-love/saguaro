# REVIEW-RESULT - p40-dense-f32-thresholds

VERDICT: MERGE-WITH-NITS

Scope note: the brief's range `16a8a61f50..HEAD` is empty - that hash IS HEAD (the REPORT commit). I reviewed
the task's full diff `6741fa171e..HEAD` (the three commits of this run: d24486e27d step 1, ad8b6a8513 step 2,
16a8a61f50 step 3/report; 7 files, +283/-13) against PLAN-p40-dense-f32-thresholds.md and
REPORT-p40-dense-f32-thresholds.md, and against ref/issue-16-thresholds.md (the tester's measurements the plan
names). Read-only: this file is the only thing written; nothing edited, nothing else committed.

## Plan conformance

| item | what the PLAN requires | state |
|---|---|---|
| 1 | sm_61 DENSE_F32 minimum T per shape set to gate 768, qkv 640, out 8192 (from 256/512/4096); change only the Pascal defaults; env overrides keep working | done (d24486e27d) - engines/qfn/src/prefill/gemm.cu:1094-1096 carry 640 / 768 / 8192, matching the plan and the reporter's suggestion (ref/issue-16-thresholds.md:30); only the kQwen4 branch moved, Flash-Next's gemm.cu:1099-1101 untouched; the env overrides are untouched (gemm.cu:1071-1081 `SAGUARO_DENSE_F32` + `dense_f32_on`'s cc 6.x gate, gemm.hpp:147 `gemm_set_dense_f32`, nv_defaults.cpp:85's sm_61 row) and the new test asserts they stay wired; the route reads the table live at its two use sites (gemm.cu:1558, gemm.cu:2018), both under the pre-sm_75 build / cc 6.x gates, so no stale copy exists |
| 2 | CPU/source test for the table asserting the new values; one docs line; a CHANGELOG bullet under the unreleased 1.3.11 heading, no names | done (ad8b6a8513) - tools/test_dense_f32_thresholds.py (new, 7 tests; I ran it: OK, and the negative control below); docs/SETTINGS.md:2497's one line carries the new values; CHANGELOG.md:22-35's bullet under "### Saguaro 1.3.11 (unreleased)", no names. The heading did not exist in this tree, so the run created it and moved VERSION 1.3.9 -> 1.3.11-dev - a decision beyond the plan's letter, disclosed (REPORT open question 1); I verified the pin it serves (serve/test_update.py:112-119, regex re-run by hand: heading 1.3.11 == VERSION 1.3.11-dev) and the cited precedents (86ed5f00b7, c75989d8b0 exist and did what the report says). The bullet itself is under the unreleased 1.3.11 heading as the plan asks, so the item is satisfied, with the VERSION move flagged to the release owner (the sibling 1.3.10 branches make a merge collision likely - the report says so) |
| 3 | No GPU runs here; Paul's P40 checks it at the batch with the PR #19/#20 card tests | done (16a8a61f50) - no GPU run in the diff or the report; the two .cu changes were compile-checked only (scratch/p40-thresholds/*.o; nvcc is not on this review shell's PATH so I could not re-run the syntax check - the real CUDA 12.x sm_61 build is the manager's GPU-list item 3 anyway); REPORT-p40-dense-f32-thresholds.md:98-115 hands the manager a 4-item GPU list (gemm_f32_parity on the P40, the engine read A/B at the batch, the real pre-sm_75 build, the optional P100 smoke) |

No required item is absent or postponed by the coder; the autotune 4096/8192-bucket follow-up is the reporter's
suggestion (ref/issue-16-thresholds.md:30), not a plan item, and the report carries it as open question 2.

## Findings

No correctness bug found.

- The three new values match the plan and the measurement they cite: at 640 the qkv route is +2 %, at 768 the
  gate +2 %, at 8192 all three win (+6 % to +13 %), and every loss below is avoided (ref/issue-16-thresholds.md's
  table: gate -16 % at 512, out -12 % at 768); all three sit above the measured bitwise-divergence region
  (T 128 / 256 / 512), so the bitwise side is kept (gemm.cu:1089-1093's comment and the CHANGELOG bullet
  reproduce the reporter's numbers correctly - I checked each against ref/issue-16-thresholds.md).
- Feature OFF is unchanged: the route's gate (gemm.cu:1558-1559) needs `dense_f32_on() || at_f32`; with
  `SAGUARO_DENSE_F32` unset/0 and no autotune table the condition fails whatever min_t says and the FP16 call
  runs as before. Off pre-sm_75 builds never read the table at all (gemm.cu:1546's compile guard, gemm.cu:2017's).
  A stale autotune table cannot resurrect the route below a new min_t either: gemm.cu:1558-1559 re-reads the live
  table, so an old "fp32" winner at T 512 now fails `T >= min_t` (640/768) and the FP16 call runs - the intended
  direction. Decode (`beta != 0`) never took the route (gemm.cu:1558) and is untouched.
- Locks / threads / stdout: the diff adds no lock, thread or output; the route's one stderr line (gemm.cu:1565-1570)
  and the parity test's `setvbuf` (gemm_f32_parity.cu:48) are as before. Nothing to interleave.
- Generated file: serve/qfn_engine.py is untouched and carries no copy of the table (no `dense_f32`/`DENSE_F32`
  match in it), so nothing needed regeneration; the table lives only in gemm.cu and its two consumers read it live.
- Tests really exercise the change: tools/test_dense_f32_thresholds.py parses the table out of gemm.cu's source and
  evaluates it, pins the kQwen4 values to exactly 640/768/8192 and nothing else (:55-58), refuses every other shape
  (:60-63), keeps Flash-Next's branch on issue #14's values (:65-73), and pins gemm_f32_parity's eight first-Ts to
  the table (:92-96). I re-ran the negative control the report claims (REPORT:54-55): the test's own parser on the
  pre-change table (`git show 6741fa171e:engines/qfn/src/prefill/gemm.cu`) answers 256/512/4096 and fails every new
  assertion (scratch/review/negative_control.py, output kept). The parity test's new sweep starts are not a weakened
  assertion: below a shape's min_t the route's own gate (gemm.cu:1558) makes both arms the same FP16 call whatever
  the hook says, so those sizes would pass vacuously; "qwen4 out" covering the single T 8192 is forced by the table
  (min_t == TMAX), as the report discloses (REPORT:38-40).
- gemm_f32_parity.cu's header and shape comments are spent accurately (gemm_f32_parity.cu:5-7, :70-73); the ik2
  engine's separate "from 512" route (docs/INKLING2-MINI.md:138, src/ik2/ik2_pascal.cu) is a different engine and
  correctly untouched; no other doc or test carries the Qwen4 thresholds (DIVERGENCE.md:599-605 and FEATURES.md:399
  name the route without values; no test pins the old 256/512/4096 for these shapes).
- No paths outside the repo (the new test reads ROOT-relative paths only), no secrets, no attribution lines in the
  three commits, each commit carries only its step's files, working tree clean, scratch/ gitignored.

Nits (none blocking):

- N-1 (REPORT:33 and the step-1 commit message): the autotune sweep's use of the table is cited as gemm.cu:2015;
  the line is gemm.cu:2018 (2015 is the bf16 branch). Wording only.
- N-2 (gemm.cu:1082-1086): the function-level comment above `dense_f32_min_t` still says "the measured shapes only"
  and lists only the Flash-Next shapes; the Qwen4 shapes are now measured too (the why sits in the branch comment at
  gemm.cu:1089-1093). Cosmetic.
- N-3 (gemm_f32_parity.cu:121-122): the `--bench` T set {560, 2048, 4096, 7040, 7041} was not revisited with the
  new first-Ts - "qwen4 out" (t_min 8192) now prints no bench line at all (every entry is skipped at :122), and 560
  falls below qkv's 640. The bitwise sweep still covers T 8192 for out (:94-95), so this costs timing visibility
  only; if the manager wants the out route timed at 8192, add 8192 to that set.
- N-4 (REPORT:54-55): "the pre-change table ... out of HEAD~1's gemm.cu" - from the report commit, HEAD~1 is
  ad8b6a8513, which already carries the new table; the pre-change table is at the base 6741fa171e. The claim itself
  reproduces against that base (verified above); wording only.

## Tests run (this review, CPU only, one module at a time)

| what | command | result |
|---|---|---|
| the plan's named test | `/opt/llm/saguaro/.venv/bin/python -m unittest tools.test_dense_f32_thresholds -v` | 7 tests, OK |
| the report's negative control | scratch/review/negative_control.py (the test's own parser on 6741fa171e's gemm.cu) | fails every new assertion, as claimed |
| the VERSION/CHANGELOG pin | the regex of serve/test_update.py:117-119, re-run by hand | heading 1.3.11 == VERSION 1.3.11-dev, ok |

No other test module was run (the plan names no other); no GPU, engine or `nvidia-smi` touched; the nvcc syntax
checks were not re-run (no nvcc on this shell's PATH) - the real sm_61 build stays the manager's.

## GPU tests left to the manager

The report's list (REPORT:98-115) stands as written and complete - gemm_f32_parity on the P40 (exit 0; the box's
cuBLAS is the authority), the engine read A/B at the batch with the PR #19/#20 card tests, the real CUDA 12.x sm_61
build of both changed files, the optional P100 smoke. This review adds nothing to it.

Rules checked: none touched - plans/arch-next/SPEC-saguaro.md is not in this tree and the diff (a default-table
constant, its CPU/source test, docs, CHANGELOG, VERSION) names no SPEC rule; this review carries the lint's two
format pieces itself (the conformance table above and this line, per tools/review_lint.py on
saguaro/q1-p0-review-lint, VER-6 / VER-6a / VER-6b).