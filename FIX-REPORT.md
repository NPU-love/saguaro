# FIX-REPORT.md - the REVIEW-RESULT.md findings, each mapped to what changed (or why not)

Scope: `REVIEW-RESULT.md`'s verdict was FIX-FIRST with one FIX-FIRST bug (F1) and seven nits (N1-N7). All eight are
fixed here, one commit each, in the review's own numbering. Files touched: `tools/gate/run.py` and
`tools/gate/test_gate_run.py` only - no other file, no generated file, `serve/qfn_engine.py` untouched. The test
module the plan names (`tools/gate/test_gate_run.py`) was run once after every fix, one at a time, CPU-only with
the sanctioned venv python: 38, 39, 40, 41, 41, 42, 43, 46 tests, all OK (the final run: **46 OK in 0.116 s**).

## Finding -> change

**F1 (FIX-FIRST): the result JSON's `tree_stamp` was always empty on the real CLI path** - FIXED, `890afa9699`.
`gs_checks` now returns a 4-tuple `(checks, refusals, notes, tree)` - the checked-out tree stamp it resolved, or
`None` only on the tree-stamp refusal - and `run_gate` records that resolved stamp in the result JSON
(`result["tree_stamp"]`), so the field carries the stamp the checks actually ran against on every path, including
`main()`'s (ARCH 15.1's all-gates row; PERF-8's "a recorded number must name the build it came from"). Tests: the
three `gs_checks` unpackings follow the 4-tuple (one now also pins `tree == self.tree`), the explicit-tree pass
test pins `result["tree_stamp"] == self.tree`, and the review's asked-for `tree=None` test
(`test_run_gate_tree_none_resolves_and_records_the_stamp`) runs `run_gate` without a tree against a build stamped
with the checkout's real `tree_stamp()` and pins the JSON field.

**N1: `clocks_state` ignored its `rc`** - FIXED, `dec9ccd73d`. `clocks_state` returns None (unknown - which
refuses) for any `rc != 0`, including the runner's error path's `rc None`, before consulting the wording: a failed
command whose output happens to contain "locked" can no longer pass the lock check. `rc == 0` keeps the previous
wording rules. Pinned by `test_clocks_failed_command_does_not_vouch` for both the `rc 1` and `rc None` shapes.
(Conservative side effect, noted for the manager: a real tool that exits non-zero while printing "unlocked" now
refuses as "cannot be read" rather than "not locked" - both refuse; the wording is REPORT open question 1 anyway.)

**N2: the PASS line said "clocks verified" even when the clock check skipped** - FIXED, `365159bc1f`. The verdict
line now prints the clock check's own note from `checks` (`clocks: locked` only when the check verified locked
clocks; the AMD/single-card/unknown skip notes otherwise), so the line can never be read as a locked-clocks
confirmation on mortar, p40/paul, or an unknown host. Pinned on the locked pass (line ends `clocks: locked`) and
by `test_run_gate_pass_line_on_amd_does_not_claim_clocks_verified` (mortar's PASS line carries the "not NVIDIA"
note, never "clocks verified").

**N3: `HOST_VENDORS` had "paul" but `HOST_CARDS` did not** - FIXED, `e9bdf7cf0e`. `HOST_CARDS` gains
`"paul": 1` (the single P40, ARCH 17/15.1's "idle only"), so a run on paul whose config names no gpu list skips
the clock-lock check with the truthful single-card note instead of "the host is unknown". The two tables now hold
the same boxes, pinned by `test_paul_is_known_single_card`'s `set(HOST_VENDORS) == set(HOST_CARDS)` assertion -
the reconciliation the review offered as the alternative to the row.

**N4: `resolve_build_dir`'s `cfg_path` parameter was unused** - FIXED (dropped), `1430a6533e`. The parameter is
gone; the folder comes from `--build-dir`, `SAGUARO_TEST_EXE`, or the config's exe, never the config's path.
The one caller (`run_gate`) and the test's four call sites follow.

**N5: `claim_refusal` matched the tag as a substring** - FIXED, `d89579d8f5`. The tag must now be a whole token
of the CLAIM line: the regex `CLAIM\s+<tag>(?=$|[\s:])` matches the tag only at end-of-line, before whitespace,
or before ":" - so `CLAIM gate-GS-mangonel-extra: ...` and `CLAIM gate-GS-mangonelx: ...` no longer stand in for
this run's `gate-GS-mangonel`, while this run's own colon and space-less shapes still match. Pinned by
`test_claim_tag_substring_does_not_stand_in` and the extended `test_this_runs_claim_passes`.

**N6: the tree-stamp refusal short-circuited the dry-run to 1 of 5 lines** - FIXED, `d4c71d0a9b`. On an
uncomputable stamp the remaining four checks now get rows in `checks` reading "skipped: the tree stamp cannot be
computed, so <check> does not run" (appended directly - they are NOT refusals, the gate still refuses on the tree
stamp alone, in the plan's order), and `--dry-run` prints them as `SKIP` lines, so PLAN item 3's "prints the
checks" contract holds on that path too. Pinned by
`test_tree_stamp_uncomputable_dry_run_lists_skipped_checks` (1 REFUSE + 4 SKIP).

**N7: no test drove `main()`/argparse** - FIXED, `97007a7625`. Three tests drive the shipped CLI end to end:
a pass (`--gate/--host/--config/--arms/--out/--build-dir`) that asserts rc 0 and the result JSON's `tree_stamp`
- F1's CLI path, now covered - a `--dry-run` with the `--claim-tag` seam that asserts rc 0 and writes nothing,
and a refusal that asserts rc 1 with the fix text and no output dir. `STATUS_FILE` is patched to the scratch fake
for the duration (a `fake_status_file` context manager), so no test ever reads `/tmp/gpu-status`; the unknown-host
config keeps the real clock runner out of the run entirely.

Nothing was left unfixed. The review's two "would not leave" nits (N1, N3) are in.

## Tests

- The plan's one named module, `tools/gate/test_gate_run.py`, run once per fix, one at a time,
  `/opt/llm/saguaro/.venv/bin/python`, CPU-only: final state **46 tests OK in 0.116 s** (37 before this pass:
  +1 F1, +1 N1, +1 N2, +1 N3, +1 N5, +1 N6, +3 N7). No test was weakened; every assertion added, none removed.
- No GPU anything: no CUDA/HIP binaries, no engine, no nvidia-smi, not even a stub. The only subprocesses are the
  placeholder's `git rev-parse` (in-repo, CPU) inside tests that already used it.

## GPU work left to the manager (none run here)

The REPORT section 4's list stands, with two adjustments this pass makes:

1. the real mangonel GS run with a clean build, a real CLAIM line and the real `llm-gpu-clocks status` - now also
   the first check that F1's fix lands: the result JSON's `tree_stamp` must be the checkout's 40-char git-tree
   hash, and the PASS line's clocks clause must match the real status wording (REPORT open question 1);
2. the refusals on a real host (unchanged);
3. mortar's AMD skip - the PASS line now prints the skip note itself (N2), worth eyeballing - and the
   release_gate wiring with `--claim-tag` (unchanged);
4. p40/mac/paul skip notes - paul's note is now the truthful single-card one (N3);
5. one card number taken through the gate end to end once P1 folds the measurements in (unchanged).

## House notes

- One commit per finding, each `git add`ing only the two files it changed; no `git add -A`, no stash, no
  attribution lines. This report is the last commit.
- `scratch/` stays gitignored and clean (the test harness removes its `gate-tests-<pid>` folders; the one debug
  folder used while writing the N7 tests was removed before committing).
- Unattended: no questions asked, every step carried through. Relative paths only (the sanctioned venv python the
  one absolute path); nothing outside the worktree read, listed or written - the N7 tests specifically never touch
  `/tmp/gpu-status`.