# REVIEW-RESULT.md - re-review of `git diff 03991d8aa7..HEAD` after the FIX-REPORT pass (PLAN-p0-gate-run / REPORT-p0-gate-run)

VERDICT: MERGE

The previous review's one FIX-FIRST bug (F1) and all seven nits (N1-N7) are fixed, each pinned by a test; the
plan's named module re-runs clean (**46 tests OK in 0.118 s**, my own run, CPU-only); all four PLAN items are
landed and mapped to commits; no test was weakened; the feature-OFF tree is byte-identical (the diff touches no
existing code - `tools/gate/run.py` and `tools/gate/test_gate_run.py` are new, the rest is documentation).

## What was reviewed

- `git diff 03991d8aa7..HEAD` = 14 commits: the coder's 5 (994161f012, 8218b4b524, e7dcaf2b16, e95525ddb6,
  6be4b1991a), the first review (8484b7e508), the fix pass (890afa9699 F1, dec9ccd73d N1, 365159bc1f N2,
  e9bdf7cf0e N3, 1430a6533e N4, d89579d8f5 N5, d4c71d0a9b N6, 97007a7625 N7) and its report (5fb9228514).
  Name-status: `tools/gate/run.py` (new, 428 lines), `tools/gate/test_gate_run.py` (new, 497 lines, 46 tests),
  `REPORT-p0-gate-run.md`, `REVIEW-RESULT.md`, `FIX-REPORT.md` (docs). Nothing else - no engine file, no CMake,
  no existing config or test.
- Tests: `tools/gate/test_gate_run.py` run once with `/opt/llm/saguaro/.venv/bin/python` - **46 tests OK in
  0.118 s**, matching FIX-REPORT.md's final count. No GPU code, engine or nvidia-smi of any kind was run here.

## The eight fixes, each verified in code and pinned by a test

- **F1 (was FIX-FIRST): result JSON's `tree_stamp` empty on the CLI path** - FIXED, 890afa9699. `gs_checks` now
  returns the resolved tree (run.py:305, `None` only on the tree-stamp refusal), `run_gate` unpacks it (run.py:357)
  and records it (run.py:388). On every pass path the field carries the stamp the checks ran against. Pinned by
  `test_run_gate_tree_none_resolves_and_records_the_stamp` (test_gate_run.py:344) and the CLI test
  `test_main_pass_writes_the_result_json_with_the_tree_stamp` (test_gate_run.py:437). The `tree or ""` fallback at
  run.py:388 is now unreachable on a pass (a `None` tree always refuses), so it is dead-but-harmless.
- **N1: `clocks_state` ignored `rc`** - FIXED, dec9ccd73d. `rc != 0` (including the runner's error-path `None`)
  returns None/unknown before the wording is consulted (run.py:205-206). Pinned by
  `test_clocks_failed_command_does_not_vouch` (test_gate_run.py:229) for both rc 1 and rc None.
- **N2: PASS line said "clocks verified" when the check skipped** - FIXED, 365159bc1f. The verdict prints the
  clock check's own note (run.py:377-379). Pinned by `test_run_gate_pass_line_on_amd_does_not_claim_clocks_verified`
  (test_gate_run.py:357) and the locked pass's `clocks: locked` suffix (test_gate_run.py:333).
- **N3: `HOST_VENDORS`/`HOST_CARDS` disagreed on paul** - FIXED, e9bdf7cf0e. `HOST_CARDS["paul"] = 1` (run.py:70);
  `test_paul_is_known_single_card` pins `set(HOST_VENDORS) == set(HOST_CARDS)` (test_gate_run.py:252-259).
- **N4: `resolve_build_dir`'s unused `cfg_path`** - FIXED (dropped), 1430a6533e. run.py:326, caller run.py:356,
  test call sites follow (test_gate_run.py:479).
- **N5: claim tag matched as substring** - FIXED, d89579d8f5. Whole-token regex `CLAIM\s+<tag>(?=$|[\s:])`
  (run.py:156); the line shapes release_gate.py:287 and claim.sh:8 actually write still match. Pinned by
  `test_claim_tag_substring_does_not_stand_in` (test_gate_run.py:188) and the extended `test_this_runs_claim_passes`
  (test_gate_run.py:182).
- **N6: tree-stamp refusal short-circuited the dry-run** - FIXED, d4c71d0a9b. The four remaining checks get
  "skipped:" rows (run.py:290-294, not refusals - the gate still refuses on the stamp alone) and `--dry-run` prints
  them as SKIP (run.py:367). Pinned by `test_tree_stamp_uncomputable_dry_run_lists_skipped_checks`
  (test_gate_run.py:101, 1 REFUSE + 4 SKIP).
- **N7: no test drove `main()`/argparse** - FIXED, 97007a7625. Three end-to-end CLI tests (test_gate_run.py:437,
  454, 467) with `STATUS_FILE` patched to the scratch fake, covering the pass (with F1's CLI path), the dry-run with
  the `--claim-tag` seam, and the refusal's rc 1. No test reads `/tmp/gpu-status`.

FIX-REPORT.md's mapping is honest: every claimed change is in the diff at the cited shape, one commit per finding,
and its test counts (38/39/40/41/41/42/43/46) match the commits.

## Brief checks

- **Correctness**: the four GS refusals fire in the plan's order before anything is measured (run.py:295-304), each
  names its fix (audited by `test_every_refusal_names_its_fix`, test_gate_run.py:285). `config_refusal`'s Turbo
  shape (`isinstance(cfg.get("turbo"), dict)`, run.py:140) matches `serve/models.py:1360-1361`'s `turbo_on` exactly
  (verified). `gpu_count`/`vendor_of` read the config keys real configs use (checked against
  `configs/Inkling-2-Mini-UD-Q4_K_XL.json`: `"gpu": [2, 3]` -> 2, `--gpus` fallback works). The dry-run writes no
  JSON and mirrors the verdict in the exit code (run.py:362-369).
- **Feature OFF unchanged**: satisfied. No existing file is modified by the coder's commits; the gate is a new
  tool nothing else imports. `serve/qfn_engine.py` and every engine file untouched (name-status verified) - no
  generated-file concern; the generator rule was not triggered.
- **Locks / threads / stdout**: no locks taken, nothing threaded; `main` prints each line with `flush=True` in one
  process (run.py:422-423). The claim read of `/tmp/gpu-status` is a single read before any measurement
  (run.py:152-155); the flock race is REPORT open question 5, correctly left to the P0-item-3 wiring.
- **Tests really exercise the change**: yes - the CLI surface is now pinned end to end (N7), every refusal has a
  test, and the F1/N1/N2/N5/N6 regressions each carry the test the previous review asked for.
- **Paths / secrets**: no secrets. Tests fake everything under `scratch/` (gitignored, cleaned - working tree
  clean at review time). `/tmp/gpu-status` is read-only by design on real runs; no test touches it. `--out`
  defaults to in-repo `scratch/gate`.

## Remaining nits (non-blocking, no action required to merge)

1. `tree_stamp()` (run.py:84) hashes HEAD's tree, so a checkout with uncommitted modifications to tracked files
   still stamps as HEAD. That is the plan's sanctioned placeholder (build-stamp-1310 replaces it, and its stamp is
   meant to cover the working files); worth remembering for whoever lands the build step.
2. `--out`'s default `scratch/gate` (run.py:411) is CWD-relative: a run from outside the repo would write outside
   the worktree. Caller's choice, not a default hazard inside the repo.

## Plan conformance (binding, Ken 12-15)

| PLAN-p0-gate-run item | Required | Status |
|---|---|---|
| 1. `tools/gate/run.py` built on `tools/card_tests/cardrun.py`: one entry for every card gate | done | **done** - 994161f012: CLI `--gate/--host/--config/--arms` (+`--out/--build-dir/--dry-run/--claim-tag`), GATES GS..GM (run.py:55), `cardrun` used for `family_of`/`test_exe` (run.py:48, 97, 333), every non-GS gate refuses with its pointer (run.py:351-354). Items 1-2 sharing one commit is acceptable: the plan requires the REPORT to map items to commits, not one commit per item. |
| 2. GS refusals before any measurement: (a) clean build dir / tree stamp (build-stamp-1310's stamp if merged, else git-tree-hash placeholder with a TODO naming it); (b) force_config / Turbo; (c) no GPU CLAIM line for this run in /tmp/gpu-status; (d) clocks not locked on multi-card NVIDIA | done | **done** - 994161f012: (a) run.py:105-130, four refusals; placeholder `tree_stamp()` with `TODO(build-stamp-1310)` naming `tools/stamp.py` (run.py:74-88) - correct clause, build-stamp-1310 is not merged in this tree (`tools/stamp.py` absent); (b) run.py:133-143, Turbo shape verified against `serve/models.py:1360`; (c) run.py:146-162, tag `gate-<gate>-<host>` whole-token, `--claim-tag` seam for release_gate.py's `CLAIM release-gate:` block (release_gate.py:287 verified); (d) run.py:228-258, multi-card NVIDIA only, unlocked OR unreadable refuses, AMD/single-card/unknown skip with a note (PERF-6's exception). Order pinned by `test_gs_checks_run_in_order_and_report_every_check` (test_gate_run.py:302). |
| 3. Each refusal names the fix; a `--dry-run` that only prints the checks | done | **done** - 8218b4b524 (+ d4c71d0a9b for the N6 path): every refusal carries "fix:" (test_gate_run.py:285); `--dry-run` prints all five checks with verdicts, writes nothing, mirrors the verdict in the exit code (run.py:362-369; tests at test_gate_run.py:379, 391, 454). |
| 4. CPU tests with fakes for each refusal; no card runs; REPORT maps 1-4 to commits | done | **done** - e7dcaf2b16 + e95525ddb6 + 6be4b1991a: 37 tests at report time, all faked under `scratch/`, no card. I re-ran the module: **46 OK** (37 + the fix pass's 9). REPORT section 2's table maps items 1-4 to commits. |

- No required item missing or deferred by the coder. `ignore_machine_profile` is in ARCH 15.1's GS row but NOT in
  the binding plan's item list and the key does not exist in this tree (P2a lands it) - correctly not implemented,
  flagged in REPORT open question 4; the manager should keep it on the P2a list.
- No test changed from "answered" to "refused/fails"; no assertion weakened anywhere in the diff (the fix pass only
  added tests and the N4/N7 signature changes followed their tests; every fix commit reports its test count rising,
  37 -> 46, consistent with the log).
- House notes verified: named-path commits (each fix commit touches only run.py/test_gate_run.py, or the report),
  no Co-Authored-By / Claude-Session / Assisted-by trailers (checked over the range), no `git add -A`, working tree
  clean, `scratch/` gitignored, PLAN-p0-gate-run.md untracked.

## GPU work left to the manager (none run in this review)

REPORT section 4's list stands, with FIX-REPORT's two adjustments (the real mangonel run also verifies F1's
`tree_stamp` field and N2's PASS-line wording against the real `llm-gpu-clocks status` output - REPORT open
question 1):

1. **mangonel (4x T4), the real GS run**: clean build dir whose clean build wrote `build/<engine>.clean` +
   `<engine>.stamp` carrying the SAME placeholder stamp (REPORT open question 2's clause), a real CLAIM line in
   /tmp/gpu-status, the real `sudo -n llm-gpu-clocks status`; verify the pass, the result JSON (including the
   40-char `tree_stamp`) under the chosen `--out`, and the clocks wording against `clocks_state`'s contract.
2. **The refusals on a real host** (at least mangonel): incremental build (no marker), stamp of another tree,
   force_config / Turbo config, missing CLAIM line, clocks unlocked - each refuses with its fix.
3. **mortar (9070 XT, HIP)**: the AMD skip note now printed on the PASS line itself (N2) - worth eyeballing; and
   the release_gate wiring (P0 item 3) with `--claim-tag` naming release_gate's own claim block.
4. **paul/p40 (single card) and the Mac**: the skip notes (paul's is now the truthful single-card note, N3).
5. **A card number taken through the gate**: one G-gate run (once P1 folds the measurements in) whose result JSON
   the release records - the PERF-8 chain end to end.

## Bottom line

MERGE. F1 and N1-N7 are all fixed and pinned, the plan's four items are done and mapped, the named module passes
(46 OK, my run), and the two remaining notes (HEAD-tree placeholder, CWD-relative `--out`) are inherent to the
plan's sanctioned placeholder and the caller's CLI choice. The GPU list above is the manager's.