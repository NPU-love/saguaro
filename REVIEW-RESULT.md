# REVIEW-RESULT.md - p6-calibrate-driver review (read-only; this file is the only one written)

VERDICT: MERGE-WITH-NITS

Review of `git diff 8136ddd99080d235aed6b12d7c31070089edbab7..HEAD` (branch `saguaro/q1-p6-calibrate-driver`,
HEAD `1bc789b089`; 6 commits: steps 1-5 `c45deb4cd5`, `287236bda9`, `78bf3e32bc`, `fcc8d8f496`,
`f380098172`, the report `1bc789b089`) against `PLAN-p6-calibrate-driver.md` and
`REPORT-p6-calibrate-driver.md`. Working tree clean at review start. All runs CPU-only: no GPU, no engine
run, no `nvidia-smi` load - the ten test modules the report names, run one at a time, all pass on HEAD
(`tools.test_calibrate_driver` 57 OK, `test_calibrate` 14, `test_calibrate_glm` 30, `test_calibrate_draft`
16, `test_ds4_drafter` 13, `test_qfn_calibrate` 25, `test_calibrate_ds4_tp` 26,
`test_calibrate_ds4_cpu_threads` 7, `test_calibrate_ds4_effective_tp` 6, `test_calibrate_mm3_prefill` 13 -
every count the report claims), and `saguaro.py`, `setup.py`, `tools/mm3/calibrate.py` import clean.

## What was checked, and how

- **Measurement code kept whole.** Each old tool diffed against its family module
  (`scratch/diff_*.txt` under scratch/): the only changes are the docstring, the sys.path bootstrap
  (moved to the package `__init__`, tools/calibrate_driver/__init__.py:41-44) and the removed
  `__main__` block - every sweep, keep rule, confirmation, harness, guard and output shape is the old
  code, byte-for-byte. `ROOT` re-based `parents[1]` -> `parents[2]` resolves to the same repo root
  (tools/calibrate_driver/glm.py:46, draft.py:44, ds4_tp.py:43).
- **The shims re-export everything.** An AST comparison of every old module's top-level names against
  each shim's re-exports: nothing missing for any of the seven (only `ROOT`, the bootstrap constant, is
  not re-exported - no caller uses it; verified by grep). The `_via` seams keep the old patch surface
  working: the shims wrap `run`/`measure` passing `_via=sys.modules[__name__]`
  (tools/calibrate_ds4_tp.py:31-41, calibrate_glm.py:29-32, calibrate_draft.py:31-35,
  calibrate_mm3_prefill.py:29-32), so the patches the old tests and `tools/mm3/calibrate.py:59-64` set
  on the old modules (`prompt_ids`, `tp_candidates`, `usable_cpus`, `requests`, `measure`, `server`,
  `CAL.Session`) resolve exactly as the old module-global calls did; ds4/qfn reach the harness through
  the `calibrate_draft` shim and swap `MIN_TOKENS`/`DOC_TOKENS` on the harness's own module
  (tools/calibrate_driver/ds4.py:110-122, qfn.py:131-142), which is where `measure` reads them at call
  time (tools/calibrate_driver/draft.py:101,140-141). `test_calibrate_ds4_effective_tp.py:137-141`'s
  `calibration.CAL.Session` patch lands on the shared `calibrate_glm` module object - verified by the
  passing suite.
- **Old entry points' guards kept.** The CLI's guards mirror the old `__main__`s: draft
  `"--dflash" not in args[:-1]` (tools/calibrate_driver/__init__.py:174 - the old
  `(cfg.get("args") or [])[:-1]` included, tools/calibrate_draft.py old :__main__), ds4
  `has_drafter` (:176-179), qfn `mtp_dir is None` (:180-183), ds4-tp's `setup.gpus()` VRAM read
  (:185-188) exactly as the old `__main__` did - and that call site was never executed in this review
  (no test drives `main` with `ds4-tp`; no `nvidia-smi` ran).
- **Feature OFF unchanged.** The diff touches only `tools/calibrate*.py`, `tools/qfn_calibrate.py`, the
  new `tools/calibrate_driver/` package, the new test module and the report: `saguaro.py`, `setup.py`,
  `serve/` and every other path are untouched, so every non-calibration path is byte-identical. The
  in-process flows (setup's `calibrate_config` setup.py:1045-1070, saguaro.py's `CAL/CAL4/CD/CDS/CPF/CQ/
  CALH` calls) go through the shims to the same measurement code and write no profile - the profile is
  written only when the driver command runs (the report discloses this as a later-P-item follow-up, and
  the plan places the shims' removal and the wiring there).
- **Locks, threads, stdout.** No new locks are taken anywhere in the diff; the family modules'
  threading is the old code unchanged (strata's worker pool, the confirmations' interleaving). The CLI
  prints the measurement's `say` lines, then the profile's one-line notes, then the result JSON
  (tools/calibrate_driver/__init__.py:189-191) - single-threaded at that point, no new interleaving
  surface. The one concurrency surface the diff adds is the profile writer (M1 below).
- **Generated file.** `include/saguaro/config/tuning_table_generated.hpp` and
  `tools/gen_tuning_table.py` are not in the diff; `serve/qfn_engine.py` is not in the diff either (its
  last change, `3c6b36891c`, predates the base). `current_tuning_abi` reads the header's `kTuningAbi`
  and falls back to `"pending"` (tools/calibrate_driver/profile.py:253-262) - the header carries no
  `kTuningAbi` today (grep-verified), so profiles record `"pending"` as the report and O3 say, and
  `test_this_tree_mints_pending_until_the_registry_lands` pins the seam both ways.
- **Tests really exercise the change.** The only test file changed is the new
  `tools/test_calibrate_driver.py` (+839): no old test was edited, so no assertion was weakened. The 57
  pin the profile layer on recorded results (rows per family in the old tools' own output shapes, the
  guardrail rejections incl. the lossy key and MM3's GEMM backend, render/tomllib round trips, the
  writer's merge/replace rules, the validity matrix, the probes on injected text and fake sysfs), the
  per-family same-output equivalence through `run_family` on the recorded inputs the family tests' own
  stand-ins run on (GLM, draft, ds4, qfn, mm3-prefill field-for-field, wall-clock fields stripped;
  ds4-tp pinned at its seam - first start's env, slot-keep off, the config's own, through both paths,
  tools/test_calibrate_driver.py:652-679), the CLI surface, and all seven shims plus the driver run as
  scripts (:823-835).
- **No paths outside the repo, no secrets.** The profile layer reads `/proc/cpuinfo`,
  `/proc/driver/nvidia/version` and `/sys/class/drm` (read-only identity probes, never `nvidia-smi`,
  disclosed) and the tree's own `VERSION`/header; it writes only under the profile dir (`var/tuning`,
  git-ignored - .gitignore:83). The tests' `tempfile` temp dirs are the house pattern every family test
  module uses. No secret-like string in the diff. The report's O1 (one stray `/tmp/old_strata.txt`
  write early in the coder's run) is disclosed; it is not verifiable from inside this worktree and this
  review did not look outside it.
- **Report conformance.** The step -> commit map matches `git log` exactly; the old -> new map, the
  guardrails-as-built and the card-run list are all present and match the code (each guardrail rule
  cited in the report was located: `CALIBRATABLE` profile.py:62-67, the LOSSY set :70, the GEMM
  rejection :167-168/:190-194, the drafter families' no-row :144-147, the evidence :125-133, the ABI
  validity :424-473, the atomic writer :476-497, the device precedence :308-341).

## Findings by severity

**M1 (minor, not blocking) - the profile writer has no cross-process lock.**
`tools/calibrate_driver/profile.py:476-497` (`write_profile`) is a read-modify-write: two calibrations
running at once on one machine read the same old file and the last `os.replace` wins, dropping the
other's row. Each file is never half-written (temp + atomic replace, :495-497) and calibration is
interactive single-card work, so this is new surface rather than a regression (the old tools wrote no
profile at all) - but a lock file around the merge would close it. Worth a later-P-item fix, not a
blocker here.

**N1 (nit) - missing trailing newlines.** `tools/calibrate_driver/strata.py`, `glm.py`, `draft.py`,
`ds4.py`, `qfn.py`, `profile.py`, `__init__.py` all end without a final newline (the diffs show
`\ No newline at end of file`); `ds4_tp.py`, `mm3_prefill.py` and the shims are fine. Cosmetic.

**N2 (nit) - config read encoding widened for ds4-tp.** The CLI reads every config `utf-8-sig`
(tools/calibrate_driver/__init__.py:171); the old `tools/calibrate_ds4_tp.py` `__main__` used plain
`utf-8` (the other six old tools used `utf-8-sig`). `utf-8-sig` is a superset for BOM-less input -
behaviour identical - and strictly more forgiving for a BOM-prefixed ds4 config. Recorded for the map.

**N3 (nit) - `build_stamp_of` re-inserts `ROOT/tools` into `sys.path` on every call**
(tools/calibrate_driver/profile.py:363): the list grows with repeated calls. Harmless, untidy.

**N4 (observation, disclosed as the report's O2) - strata's end-to-end pin is at the seams.** The
strata `run()` needs a real tokenizer, so its same-output proof is (a) `test_calibrate.py`'s 14 tests
running the driver's strata module through the shim (the sweeps, keeps, pipe and worker logic on a
stand-in engine), (b) the profile-layer tests on a recorded strata result
(tools/test_calibrate_driver.py:164-212), and (c) the `run_family` dispatch recorder (:556-594) - not a
full end-to-end equivalence like the other six families. The measurement code itself is byte-identical
to the old tool (diff-verified), so the residual risk is the dispatch wiring only, which (c) pins.

**N5 (observation) - driver-major validity is asymmetric for a profile with no recorded driver.**
`validate_profile` ignores a profile whose `driver_major` differs from this machine's with one line
(tools/calibrate_driver/profile.py:455-457) - so a profile recorded on a driver-less host (no
`driver_major` in the file) is ignored on a machine that has one, while on a driver-less host the
profile's driver is "not compared" with a line (:449-454). Defensible under CFG-6 ("a profile whose ABI
or driver major differs is ignored"); the report's card-run guidance already tells the manager to name
the device on the calibrated machine. Not blocking.

**GPU / card work left to the manager** (none run here, per the plan's CPU-only scope and this
review's constraints): the report's card-run list stands as written - (1) the seven real calibrations
on card machines (strata needs the pack's tokenizer + the engine; ds4-tp the `setup.gpus()`/`nvidia-smi`
VRAM read, never exercised in this review; draft a `--dflash` config; ds4 a pack with the DSpark
drafter; mm3-prefill an engine that takes `--calibrate-prefill`; qfn the `--mtp` Lamina folder);
(2) device-key naming on the card machines; (3) the gpu::fake comparison of the driver CLI's outputs
against the recorded ones (engine-build/run work); (4) re-calibration on each machine after the real
tuning ABI lands (`gen_tuning_table.py` minting `kTuningAbi`); (5) `check` on a card machine.

## Plan conformance

Every numbered requirement of `PLAN-p6-calibrate-driver.md` (which binds ref/PLAN-migration.md P6 item
4's text "with the guardrails and tuning-ABI validity (D-024, S-16)" and the plan's own constraints):

| # | plan item | status |
|---|---|---|
| 1 | One driver replaces tools/calibrate*.py and qfn_calibrate.py, writing the machine profile file (P6.4, "with the guardrails and tuning-ABI validity (D-024, S-16)") | done - `c45deb4cd5` (profile layer: schema, guardrails, ABI validity, probes, atomic writer), `287236bda9`/`78bf3e32bc`/`fcc8d8f496` (the seven families), `f380098172` (the CLI + `run_family`); the guardrails as built verified above and pinned by the 57 tests |
| 2 | Keep every measurement the old tools make, same outputs | done - family modules carry the old measurement code unchanged (diff-verified, scratch/diff_*.txt); the old tools' own ten test modules pass against the new code, unchanged (counts above); no test weakened |
| 3 | A test compares the outputs on recorded inputs / gpu::fake | done on the CPU-provable side - `tools/test_calibrate_driver.py`'s SameOutput suite compares six families field-for-field on the recorded inputs the family tests' own stand-ins run on, strata at its seams (N4/O2); the gpu::fake axis is engine-binary work that the plan's own "CPU only (calibration runs are the manager's card work later)" scope places on the manager, and the report names it first in its card-run list (item 3 above) |
| 4 | Old entry points become thin shims that print the new command (removal is a later P item) | done - all seven shims print the driver command as scripts (pinned by test_the_old_entry_points_and_the_driver_run_as_scripts) and re-export every old name (AST-verified), so saguaro.py, setup.py, tools/mm3/calibrate.py and the tests work on the same code; removal stays a later P item as the plan says |
| 5 | REPORT covers the old -> new map, the guardrails as built, what needs a card run | done - `1bc789b089`; all three sections present and matching the code (verified above); the report's step -> commit map matches git log |
| 6 | Base int-14b; CPU only; read P6.4's exact text, the SPEC rules it names, ref/DECISIONS.md r2-Q7 | done - base `8136ddd990` is the int-14b review tip; every run in this review CPU-only; the report quotes P6.4's text and builds D-024's guardrails and S-16's ABI validity as signed (D-039) |

No required item is missing: nothing the plan names was skipped by the coder. The one axis the
environment cannot prove here (gpu::fake, engine-binary work) is the plan's own card-side scope,
disclosed by the coder in the report the plan requires it to carry - it is listed above as manager work,
not as a gap in the item.

## Rules checked

Rules checked: CFG-6 (machine tuning profile: the file, its guardrails, its validity key), DET-6 (never
lossy - the guardrail's rejection set), via decisions D-024 (r2-Q7) and S-16 (D-039) as the plan binds;
ref/SPEC-saguaro.md is the spec in this worktree (plans/arch-next/SPEC-saguaro.md absent).

---

House notes for this review: REVIEW-RESULT.md is the only file written; no code edited, nothing else
committed. Relative paths only; no `cd`, no `git stash`, no `pkill -f`/`pgrep -f`; no path outside the
worktree read, listed or written (the report's O1 not looked for, only cited); scratch/ holds this
review's diffs. No GPU, no engine, no `nvidia-smi`; the test modules the report names run one at a
time; no sub-agents; no questions asked. `tools/review_lint.py` run on this file: rc 0.