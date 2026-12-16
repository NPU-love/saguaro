# REVIEW-RESULT.md - review of `git diff 03991d8aa7..HEAD` (PLAN-p0-gate-run / REPORT-p0-gate-run)

VERDICT: FIX-FIRST

One correctness bug in the shipped CLI path (the result JSON's `tree_stamp` is always empty on a real run, and no
test covers that path); everything else is nits. All four PLAN items are landed and mapped to commits, no test was
weakened, and the feature-OFF tree is byte-identical (the diff adds three new files and touches nothing else).

## What was reviewed

- `git diff 03991d8aa7..HEAD` = 5 commits, 3 files added, 876 insertions, 0 deletions:
  `tools/gate/run.py` (new, 409 lines), `tools/gate/test_gate_run.py` (new, 369 lines, 37 tests),
  `REPORT-p0-gate-run.md` (new). No other file touched.
- Tests: `tools/gate/test_gate_run.py` run once with `/opt/llm/saguaro/.venv/bin/python` - **37 tests OK in
  0.053 s**, CPU-only, matching the report. No GPU code, engine or nvidia-smi of any kind was run in this review.

## Brief checks

- **Correctness bugs**: one (F1 below). The refusal decisions themselves are correct: the four GS refusals fire in
  the plan's order before anything is measured, and each names its fix (pinned by
  `test_every_refusal_names_its_fix`, test_gate_run.py:240).
- **Feature OFF unchanged**: satisfied. The diff is three NEW files; no existing code path, config, build file or
  test was modified, so a tree without the gate behaves byte-identically. `serve/qfn_engine.py` untouched (and not
  a generated-file concern here: no CMake, no engine change).
- **Locks / threads / stdout**: no locks are taken, nothing is threaded; `main` prints each line with `flush=True`
  in a single process (run.py:403-404). Nothing to interleave.
- **Generated files**: `serve/qfn_engine.py` and every engine file are untouched - confirmed by the diff's
  name-status (only the three additions above).
- **Tests really exercise the change**: yes, with one gap - the tests drive `run.py`'s shipped functions and
  `run_gate` with fakes (build dir, claim file, clock runner, tree literal all under `scratch/`), but no test drives
  `main()`/the CLI default path, which is exactly where F1 hides.
- **Paths / secrets**: no secrets. `/tmp/gpu-status` is READ by the gate by design (PLAN item 2c) and is never
  written; the tests pass fake status files under `scratch/` and clean up (test_gate_run.py:63-68). `--out` defaults
  to `scratch/gate` (in-repo). No path outside the repo is read or written by the tests.

## Findings by severity

### FIX-FIRST

**F1. The result JSON's `tree_stamp` is always empty on the real CLI path** - tools/gate/run.py:369
(`result["tree_stamp"] = tree or ""`). `main()` (run.py:401) calls `run_gate` without `tree`; `gs_checks` computes
the stamp internally (run.py:273-281) but does not return it, so on every real run the dedicated `tree_stamp` field
of the result JSON is `""` (the stamp only survives as a 12-char prefix inside `checks`/`notes`). ARCH 15.1's
(all-gates) row requires the result JSON to carry the stamp, and PERF-8's point is that a recorded number must name
the build it came from - a consumer reading `result["tree_stamp"]` silently gets nothing. No test covers it: every
`run_gate` test passes `tree=self.tree` explicitly (test_gate_run.py:176-184, 284-285, 300-301, 322-323, 345-347).
Fix: have `gs_checks` return the resolved tree (or resolve it in `run_gate` before the checks) and record it; add a
test that runs `run_gate` with `tree=None` and pins the JSON field. One-line-class fix; nothing else blocks.

### Nits (non-blocking)

**N1. `clocks_state` ignores its `rc`** - run.py:193, 237. A failed command (rc != 0, or None from the runner's
error path) whose output happens to contain "locked" would pass the lock check; today only the output wording is
consulted and `rc` is dead. Require `rc == 0` for a True verdict (the runner's error path already returns rc None).

**N2. The PASS line says "clocks verified" even when the clock check skipped** - run.py:359-360. On mortar (AMD),
a single-card host, or an unknown host the check passes with a note (run.py:227, 232, 235), yet the verdict line
still claims "clocks verified". Print the check's note instead (or "clocks: not applicable") so the verdict cannot
be read as a locked-clocks confirmation on those hosts.

**N3. `HOST_VENDORS` has "paul" but `HOST_CARDS` does not** - run.py:66-67. A run on host `paul` whose config names
no gpu list falls to `HOST_CARDS.get("paul")` = None and skips the clock check with the note "the host is unknown"
(run.py:231-233), though `paul` is in the vendor table. ARCH 17/15.1 name paul as a single P40 ("idle only"); add a
row (1) or reconcile the two tables so the note is truthful.

**N4. `resolve_build_dir`'s `cfg_path` parameter is unused** - run.py:312. Drop it or use it.

**N5. `claim_refusal` matches the tag as a substring** - run.py:153 (`tag in line`). A CLAIM line for a tag that
merely contains this run's tag would stand in. Exact-token or prefix-at-word-boundary matching is stricter; low
risk given the `gate-<G>-<host>` shape.

**N6. The tree-stamp refusal short-circuits `gs_checks`** - run.py:276-280: on an uncomputable stamp only that one
check is reported, so `--dry-run` prints 1 of 5 lines. Defensible (the other checks need the tree), but the dry-run
contract ("prints the checks", PLAN item 3) is met only partially in that case; worth a note or the remaining
checks' "skipped" rows.

**N7. No test drives `main()`/argparse** - the CLI surface (`--gate/--host/--config/--arms/--out/--build-dir/
--dry-run/--claim-tag`) is only smoke-tested per the report (commit messages), not pinned by a test. The F1 gap
lives here.

## Plan conformance (binding, Ken 12-15)

PLAN-p0-gate-run.md items, each required, each checked against the diff:

| Item | Required | Status |
|---|---|---|
| 1. `tools/gate/run.py` built on `tools/card_tests/cardrun.py`: one entry for every card gate | done | **done** - 994161f012: the CLI (`--gate/--host/--config/--arms`), the GATES table GS..GM (run.py:54), `cardrun` imported and used for `family_of`/`test_exe` (run.py:47, 94, 319); G0-G4/GM refuse with their pointers (run.py:339-340). The report's note that items 1-2 share one commit is acceptable: the plan does not require one commit per item, only that the REPORT maps items to commits (item 4), which it does. |
| 2. GS refusals before any measurement: (a) clean build dir / tree stamp (build-stamp-1310's stamp if merged, else git-tree-hash placeholder with a TODO naming build-stamp-1310); (b) force_config / Turbo; (c) no GPU CLAIM line for this run in /tmp/gpu-status; (d) clocks not locked on multi-card NVIDIA | done | **done** - 994161f012: (a) run.py:102-127, four refusals, placeholder `tree_stamp()` with `TODO(build-stamp-1310)` naming `tools/stamp.py` (run.py:71-85) - verified build-stamp-1310 is NOT merged here (`tools/stamp.py` absent; branch `saguaro/q1-build-stamp-1310` carries only item 3's cherry-pick d43dc771ec), so the placeholder clause is the correct one; (b) run.py:130-140, Turbo's shape matches `serve/models.py`'s `turbo_on` (isinstance dict, models.py:1360-1361); (c) run.py:143-157, the tag `gate-<gate>-<host>` means another run's CLAIM never stands in, with the `--claim-tag` seam for release_gate.py's `CLAIM release-gate:` block (release_gate.py:283-289, verified); (d) run.py:220-250, multi-card NVIDIA only, unlocked OR unreadable refuses, AMD/single-card/unknown skip with a note - PERF-6's exception honoured. Order verified by test (test_gate_run.py:262-263). |
| 3. Each refusal names the fix; a `--dry-run` that only prints the checks | done | **done** - 8218b4b524: every refusal string carries "fix:" (audited over all of them by test_every_refusal_names_its_fix, test_gate_run.py:240-254); `--dry-run` prints all five checks with verdicts and writes no result JSON, exit code mirrors the verdict (run.py:348-354, tests at test_gate_run.py:306-327). |
| 4. CPU tests with fakes for each refusal; no card runs; REPORT maps 1-4 to commits | done | **done** - e7dcaf2b16 (36 tests) + e95525ddb6 (--claim-tag seam, 37) + 6be4b1991a (REPORT): one test per refusal (verified above), all inputs faked under `scratch/`, no card. I re-ran the module: 37 OK. The REPORT's mapping table covers items 1-4 with commits. |

Conformance notes (not missing items):
- `ignore_machine_profile` appears in ARCH 15.1's GS row but NOT in PLAN item 2's list, and the key does not exist
  in this tree (introduced with P2a per PLAN-migration P2 item 6). The binding plan does not require it; the coder
  flagged it (REPORT open question 4) with the one-line plan for when the key lands. Correctly deferred - not a
  FIX-FIRST trigger, but the manager should keep it on the P2a list so the GS row and the gate converge.
- No test was changed from "answered" to "refused/fails" and no assertion was weakened: the diff adds only new
  files; nothing existing was modified.
- The report's house notes check out: named-path commits (each commit's files visible in the diff), no
  Co-Authored-By/Claude-Session/Assisted-by lines (verified in the log), `scratch/` gitignored and clean,
  PLAN-p0-gate-run.md untracked.

## GPU work left to the manager (none run in this review)

The REPORT section 4's list stands and is correct to defer: (1) the real mangonel GS run with a clean build, a real
CLAIM line and the real `llm-gpu-clocks status` (its wording is unverified - REPORT open question 1, and F1's fix
should be in first); (2) the refusals on a real host; (3) mortar's AMD skip + the release_gate wiring with
`--claim-tag`; (4) p40/mac skip notes (N3 applies to paul); (5) one card number taken through the gate end to end
once P1 folds the measurements in. Nothing here needs a GPU to fix F1.

## Bottom line

Fix F1 (record the resolved tree in the result JSON, plus a `tree=None` test), then this is a MERGE. The nits N1-N7
can ride along or land later; N1 and N3 are the ones I would not leave.