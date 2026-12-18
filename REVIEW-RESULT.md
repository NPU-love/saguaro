VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT - setup-gpu0-falsy

Read-only review of `git diff 16db01c3afc789de9333b71beee67760b140a1d2..HEAD` (3 commits: 9f55d7868d the fix,
f03a7b9b6f the tests, 8cf02ec451 the report; 4 files, +162/-6: saguaro.py, tools/test_maya_hip.py,
tools/test_setup_qwen4.py, REPORT-setup-gpu0-falsy.md) against PLAN-setup-gpu0-falsy.md and
REPORT-setup-gpu0-falsy.md. No code edited; REVIEW-RESULT.md the only file written.

## What was checked, and how

- The fix (saguaro.py:2316-2329, `keep_config_gpus`): the keep now fires only when both `--gpu` and `--gpus`
  are `None` (never truthiness), and a kept single card lands as `a.gpu = int(...)` with several as `a.gpus`.
  Traced against both readers: `check_hip_pc`'s `--gpus` branch (saguaro.py:1841, the split's, `2 <= len(want)`)
  vs its lone-card branch (:1850, `a.gpu is not None`) - a kept `"0"` in the old shape failed the split's bound
  (the bug); a kept `0` as `a.gpu` now reads as a named card. `choose_gpus` (saguaro.py:2336, check at :2348)
  reads `a.gpu` through `is not None` and accepts one card - the CUDA path the plan asked about (:2342 area).
- Byte-identity with the 1.3.11 hotfix, re-verified here: `keep_config_gpus` at HEAD is byte-identical to
  8c5e8a5354's (diff clean); the new/updated test bodies show no hunks against 8c5e8a5354 (the only 3 diff
  hunks vs that commit are in `compile_engine_hip`/Metal test areas - baseline divergence between the two
  lines, untouched by this change). All seven commits the report cites from the 1.3.x line exist in this
  repo's history (db338a05f1, 02f6b3c73c, 8c5e8a5354, 6e67c78e70, 9037982383, c9083f2a0f, adb00a77a9).
- Int-option audit (the plan's "every int option ... and any like it"): spot-verified by grep - `vision_gpu`
  (:6322), the `vram_reserve_mib` readers (:6503, :6582, :6587, :10142, :11101 ...), `ik2_gpus_asked` (:2409),
  `check_intel_pc` (:2035), `check_metal_pc` (:2152), `write_config_qwen4`'s `named` (:12874), the start paths
  (:7680, :7689) all test `is None`/`is not None`; `choose_context`'s `if a.context:` (:2764) and the
  `a.port or 8080` pattern (:6466 ...) are left as on release/1.3.x, where 0 is never a valid value. The
  report's claim holds.
- Behaviour unchanged off the buggy paths: with no flags and a multi-card config the keep still writes
  `a.gpus` identically; with `--gpu N` (N>0) or `--gpus` named, the old and new predicates both skip the keep.
  The only behaviour changes are the intended ones (`--gpu 0` now counts as given; a kept single card goes to
  `a.gpu`). No feature flag is involved.
- Generated file: `git diff` over serve/ and engines/ is 0 lines - serve/qfn_engine.py untouched, the
  generator rule trivially satisfied (no engine change at all).
- Locks/threads/stdout interleaving: none touched - `keep_config_gpus` is synchronous setup code, no locks,
  no threads, no output.
- Tests really exercise the change: the new tests call the real `keep_config_gpus` + `check_pc`/`choose_gpus`
  with the fake GPU tables; each would fail on the pre-fix code by inspection of the diff (pre-fix the keep
  turns `{"gpu": [0]}` into `a.gpus = "0"`, which `check_hip_pc`'s split branch refuses at `2 <= 1`, and
  overwrites a named `--gpu 0` with the config's set - both asserted against in the new tests). The one
  updated assertion (`test_the_rerun_keeps_the_install_gpu_set`: `a.gpus == "1"` -> `a.gpu == 1` /
  `a.gpus is None`) is NOT a weakening: the test still pins the picker landing on the install's card [1] and
  passes; the shape change is the fix's intended behaviour, byte-identical to the 1.3.x hotfix's own test.
- Both plan-named modules re-run here, one at a time, CPU-only, `CUDA_VISIBLE_DEVICES=` and
  `TMPDIR=$PWD/scratch`, venv python (logs scratch/test_setup_qwen4_review.log, scratch/test_maya_hip_review.log):
  `tools.test_setup_qwen4` Ran 111, OK, rc 0; `tools.test_maya_hip` Ran 67, OK, rc 0 - counts matching the
  report to the digit; all four new/updated tests confirmed present in the runs. No GPU code built or run, no
  engine, no nvidia-smi.
- No paths outside the repo, no secrets in the diff or the report. No Co-Authored-By / Assisted-by trailers
  over the range. Committed stepwise (fix, tests, report), `git add` by named path.

## Findings by severity

### N1 (nit) - report line citations drift a few lines from HEAD for post-fix symbols

REPORT-setup-gpu0-falsy.md:29-31 cites `ik2_gpus_asked` (:2402), `choose_gpus` (:2329), `write_config_qwen4`'s
`named` (:12867) and the start paths (:7673, :7682, :7857); at HEAD those are :2405/:2409, :2332, :12874 and
:7680/:7689 (the pre-fix citations :1841, :1850, :2316, :2348, :2035, :2152 are exact). Every reference is
unambiguously findable; the audit's substance is correct (verified above). No action owed.

### N2 (inherited, disclosed - the manager's call) - `int(prev["gpu"][0])` on a hand-edited non-integer entry

saguaro.py:2327: a config hand-edited to `"gpu": ["x"]` (or a non-list) tracebacks where the old join degraded
to the picker's clean refusal. The report discloses this as open question 1: release/1.3.x left the identical
code a NIT unfixed (its review's N2, adb00a77a9), and this port matches byte-for-byte. Fixing here alone would
diverge the two lines; hardening both is a manager decision. Not a regression introduced beyond the hotfix's
own known shape.

### INFO - `--gpus ""` edge

With an explicitly empty `--gpus ""` the old predicate fired the keep (`not ""`), the new one does not
(`"" is None` is False), so the empty string now falls through to the pickers' falsy handling instead of being
overwritten by the config's set. Arguably more correct ("given" stays given), byte-identical to the 1.3.x
hotfix, and unreachable from normal CLI use. Noted for completeness only.

### INFO - the plan's "REPORT-...untracked" line vs the run brief

The plan's last line says the report stays untracked; the coder committed it (8cf02ec451) per the run brief,
disclosed as open question 4 with the int-p3a/b/c/d precedent. The report exists, is complete and accurate -
this is a tracking deviation on a disclosed plan-vs-brief conflict, not a missing item; the manager's call to
overrule (the int-p3d review rated the same situation N1).

## Plan conformance

| # | Plan item | Status |
|---|---|---|
| 1 | Fix the keep's truthiness test on `--gpu` (`is None`, never truthiness) | done - 9f55d7868d (saguaro.py:2325) |
| 2 | Audit "every int option (--gpu and any like it)" for the same test | done - 9f55d7868d; audit in the report, spot-verified by grep here (all other int options already `is not None`; the two left alone match 1.3.x where 0 is never valid) |
| 3 | A one-card kept set goes to `a.gpu`, not `a.gpus` | done - 9f55d7868d (saguaro.py:2326-2329) |
| 4 | Check the CUDA path at saguaro.py ~2342 too | done - report's CUDA section; verified here: `choose_gpus` accepts one card (:2348), and the report's two CUDA bugs found riding the same truthiness test are real per the diff and pinned by the new tests |
| 5 | Test: `--yes` re-run of a one-card GPU 0 config, HIP | done - f03a7b9b6f (`test_a_one_card_config_keeps_its_card_through_the_hip_picker`); tools.test_maya_hip re-run here 67 OK |
| 6 | Test: `--yes` re-run of a one-card GPU 0 config, CUDA | done - f03a7b9b6f (`test_gpu_zero_counts_as_given_on_the_cuda_paths_too`); tools.test_setup_qwen4 re-run here 111 OK |
| 7 | Test: GPU 1 alone (Paul's 1.3.6 case the keep was written for) | done - f03a7b9b6f (`test_the_rerun_keeps_the_install_gpu_set` updated: pins `a.gpu 1`/`a.gpus None`, picker still [1]) |
| 8 | Test: a two-card config | done - f03a7b9b6f (`test_a_two_card_config_keeps_both_cards` + the multi-card pin `a.gpus "0,1"`) |
| 9 | "Same bug on the 1.3.x line? Say so" | done - the report answers yes, already hotfixed there as 1.3.11 (setup-single-gpu-keep, merged via 9037982383); all cited commits verified present in history; steps 1-3 ported byte-identical, step 4 (a separate feature) disclosed as not ported |
| 10 | "REPORT-setup-gpu0-falsy.md untracked" | done with disclosed deviation - committed per the run brief (8cf02ec451), open question 4, the int-p3a/b/c/d precedent; see INFO above. The report exists, complete, and committed |

No required item missing or deferred; no test turned from answered to refused; no weakened assertion (the one
updated assertion pins the fix's intended shape and still passes - see "Tests really exercise the change"
above). Nothing for the manager to reject on conformance grounds; N2 and the tracking deviation are disclosed
for the manager's call.

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md and ref/ are absent from this worktree; the
changed code is setup-CLI Python with no SPEC rule surface).

## GPU work owed to the manager (none run in this review - the cards serve other work)

The report's list stands, verified as still owed:
1. Mortar's box: `./saguaro.sh --setup --rebuild --yes --backend hip --gpu 0 ...` on the one-9070-XT install -
   the real HIP path end to end.
2. The same re-run with no `--gpu` flag (the keep's other shape) on that box.
3. A CUDA one-card GPU 0 `--yes` re-run regression on an NVIDIA box.
4. A two-card HIP box re-run (the split's branch, larger card first) - the 1.3.x review's open item, owed on
   both lines.

## Process

Review-only: no code, test or plan file edited; REVIEW-RESULT.md the only file written and the only file
committed. Both plan-named test modules run one at a time, CPU-only, `CUDA_VISIBLE_DEVICES=` and
`TMPDIR=$PWD/scratch`, the documented venv python; logs under scratch/. No GPU/CUDA/HIP binary built or run,
no engine, no nvidia-smi. Relative paths only; no cd, no git stash, no pkill -f/pgrep -f; no sub-agents; no
questions asked; worktree-contained. tools/review_lint.py run on this file before committing.