# REVIEW-RESULT.md - p11-os-prep review (read-only; this file is the only one written)

FIX-FIRST

Review of `git diff 8136ddd99080d235aed6b12d7c31070089edbab7..HEAD` (branch `saguaro/q1-p11-os-prep`, HEAD
`83697113de`; 5 commits: `75b50c3758` step 1 the Linux memlock check, `3e4a4e14cc` step 2 the Windows checks,
`8c25b5d28e` step 3 the Mac check, `48ac595c6b` step 4 the CHANGELOG bullet, `83697113de` the report) against
`PLAN-p11-os-prep.md` and `REPORT-p11-os-prep.md`. Working tree clean. All runs CPU-only and inside the worktree:
the plan's test module `tools/test_os_prep.py` (46 tests, OK - run once), `py_compile` of the three touched Python
files (clean), the CHANGELOG version-pin regex (top match `1.3.10` == `VERSION`), `git check-ignore --no-index`
for the shared exclude lines, and one scratch probe (`scratch/probe_os_prep.py`, gitignored) that calls the new
functions directly. No GPU: no CUDA/HIP build, no engine binary, no `nvidia-smi`, no GPU test run.

## Verdict

**FIX-FIRST.** Every plan item is implemented, the new verdict logic is correct and well tested (46/46 pass), and
the generated file is untouched - but the diff as it stands breaks three existing tests on this integration box
(hard `ulimit -l` 8192 KiB - the plan's own field case): the new dedicated-mode gate in `_set_up` refuses and
`sys.exit(1)`s where those tests expect the setup to proceed (F1, confirmed empirically). The fix is small - the
three tests must carry the new gate - but the series is not mergeable while it turns this box's tools suite red.
The manager also owes a confirmation on the mode derivation's effect on the three shared hosts (O1).

## Findings

### Blocking

- **F1 (the diff breaks 3 existing tests on any box whose hard memlock is under 8 GiB - this one).** The new gate
  `os_prep_check` sits in `_set_up` before the family dispatch (`saguaro.py:8416`). Its mode derivation
  (`os_prep_mode`, `saguaro.py:11560-11568`) returns "dedicated" when neither the args nor
  `prev["installer"]` carries `ram_budget_gib`, and on this box (`ulimit -Hl` = 8192 KiB, verified)
  `OP.os_prep_status("dedicated", 8.0)` returns `refuse` (verified - the probe prints the verdict and the fix
  line), so `os_prep_check` says the lines and calls `fail()` -> `sys.exit(1)` (`saguaro.py:11582-11588`). Three
  existing tests drive the real `set_up`/`_set_up` with exactly such a namespace and expect the setup to go on:
  - `tools/test_maya_parallel.py:121` `test_setup_takes_parallel_for_deepseek` and `:126`
    `test_setup_takes_parallel_for_minimax` - `maya.set_up(self.args, {"installer": {"family": ...}})`;
    `self.args` (`tools/test_maya_parallel.py:22`) has no `ram_budget_gib`; the tests assert
    `set_up_ds4`/`set_up_mm3` were called, but `SystemExit(1)` fires at `saguaro.py:8416` first.
  - `tools/test_maya_metal.py:104` `test_set_up_writes_the_gguf_once` - `maya.set_up(self.a, {})`
    (`tools/test_maya_metal.py:117`); `self.a` (`tools/test_maya_metal.py:37`) has no `ram_budget_gib`;
    `SystemExit(1)` fires before the patched family steps.
  All three pass at base `8136ddd990`: they are not among the 7 pre-existing tools-suite entries listed in
  `REPORT-int-14b.md:96-127`, which the int-14b review re-verified on this box (its commit message: tools 3135
  with only the report's pre-existing set). Empirical confirmation: `scratch/probe_os_prep.py` calls
  `os_prep_check` with the two tests' exact namespaces - both end in `SystemExit(1)` with the refuse line. The
  coder ran only the plan's named module (per the task's constraint), and the Wiring tests
  (`tools/test_os_prep.py:265-326`) patch `OP.os_prep_status`, so neither could see this (O6). The production
  behaviour itself is per D-020 (a dedicated install with too little room to pin stops with numbers and the fix);
  the defect is the un-updated tests - an incomplete change. Fix direction: carry the gate in those three tests
  (patch `os_prep_check`/`os_prep_status`, or hand the namespaces a shared-mode shape), then run the full tools
  suite - the manager's next run would otherwise show 3 new failures pointing at this change.

### Nits

- **N1 (unrelated whitespace, `CHANGELOG.md:20-21`).** The diff's only deletion is a re-indent of the Credits
  bullet's continuation line from 3 to 4 spaces (`   see NOTICE.md...` -> `    see NOTICE.md...`). Rendering is
  identical (still a continuation of the bullet's paragraph, `cat -A` verified); unrelated to the feature. Either
  restore the original indentation or call it an explicit cleanup in the commit.
- **N2 (`--check`'s `prev` is not re-derived per family).** The `--check` call (`saguaro.py:15778`) passes
  `prev = read_json(have[0])` (`saguaro.py:15721`) - the most recent config, which may belong to a different
  family than the one being checked - while `_set_up` re-derives `prev` for the chosen family
  (`saguaro.py:8413-8415`). With configs of several families installed, `--check`'s `os_prep_mode` can read the
  wrong family's `ram_budget_gib` and report the other mode. Minor: the rest of the `--check` branch uses the same
  `prev`, and the mode derivation is a disclosed stopgap (O1).

### Observations (for the manager, not defects of this change)

- **O1 (mode derivation vs MEM-11's shared hosts).** MEM-11 (`ref/SPEC-saguaro.md:59`): "Paul, mortar and
  mangonel are shared machines and run shared mode." `os_prep_mode` derives the mode from the RAM budget's shape
  (a picked budget -> shared; nothing picked -> dedicated) because `memory_mode` is not yet wired into the setup -
  it is only seeded in the settings schema (`tools/test_settings_schema.py:39,44`). If the three hosts run setup
  with no RAM budget picked, the new gate treats them as dedicated and refuses on a low memlock. Disclosed in the
  report's open question 1 (stopgap until P5 wires dedicated mode as a first-class mode). The manager should
  confirm the three hosts' configs pick a RAM budget (or their memlock is unlimited) so a shared host is never
  refused.
- **O2 (readers untested off-platform, disclosed).** The verdicts are pure and fake-tested (46 tests); the
  readers (`linux_memlock_state`, `windows_lock_pages_state`, `windows_vs_clang_state`,
  `mac_wired_limit_state`, `tools/os_prep.py:125,182,248,315`) and the under-unit Linux path run only on their
  real OS. The report lists them as owed to real machines (`REPORT-p11-os-prep.md:92-99`). The plan asks for the
  checks "as a pure function with a fake-OS test" - met.
- **O3 (`--check` exits 0 on a refusal, disclosed).** Report open question 3: `--check` reports a dedicated
  refusal as a warn line and the run goes on (`saguaro.py:11583-11584`), exit 0; the plan does not require
  otherwise. Whether `--check` should exit non-zero on a dedicated refusal is the manager's call.
- **O4 (the report is committed; the plan says "untracked", disclosed).** The plan's last line says
  "REPORT-p11-os-prep.md untracked"; the coder committed it (`83697113de`), force-added past the shared
  `info/exclude` (verified: `git check-ignore --no-index` shows `REVIEW-RESULT.md` at line 42 and
  `REPORT-p11-os-prep.md` matching `REPORT-*.md` at line 1649 there), following the house way - int-14b's report
  was committed the same way (`edc1808e66`) and passed its review. Disclosed in the report's open question 6.
  The report exists and is complete - a skipped item this is not; the tracking-state deviation is noted for the
  manager.
- **O5 (ordering, disclosed, cosmetic).** The verdict lines print in `_set_up` before the family's step-1 header
  (`check_pc`, `saguaro.py:8437`) because `check_pc` does not see the config before (report open question 4).
- **O6 (the wiring tests' blind spot - the gap that let F1 through).** The Wiring tests
  (`tools/test_os_prep.py:283-326`) patch `OP.os_prep_status`, so they verify what `os_prep_check` does with a
  verdict but never that the real `_set_up` integration is suite-safe. One full tools-suite run after step 1
  would have caught F1.

## Checks performed (with the results)

- **Correctness.** The verdict logic traced end to end and found sound: the unit fallback and the two-fixes
  logic (`tools/os_prep.py:107-119`, incl. the UNLIMITED-vs-short-rlimit branch, tested at
  `tools/test_os_prep.py:95-99`), the cgroup v1/v2 parser (`tools/os_prep.py:48-59`), the systemctl value parser
  incl. bytes->KiB and "infinity" (`tools/os_prep.py:62-74`), the Windows ctypes token walk with the handle
  closed in a `finally` (`tools/os_prep.py:182-217`), the merge's worst-status-wins (`tools/os_prep.py:333-343`),
  the platform dispatch (`tools/os_prep.py:346-364`). The 8 GiB need matches qfn_fit's floor
  (`tools/qfn_fit.py:214`: `tier = max(8, ...)`) and `saguaro.sh`'s 8388608 KiB figure (`saguaro.sh:20-21`).
  The `_llvm_clang_cl` rule matches `saguaro.py`'s `find_clang_cl` (`saguaro.py:3372-3384`, ProgramW6432-first -
  verified side by side). No correctness bug found in the new logic itself.
- **Feature-OFF / unchanged paths.** There is no OFF switch; when there is nothing to say, `os_prep_check`
  returns without printing (`saguaro.py:11580-11581`, pinned by `tools/test_os_prep.py:283-288`), and on a box
  with an unlimited limit the Linux verdict is silent ok. The diff is additive only: no existing function is
  edited (`memlock_tier_warn` `saguaro.py:11535-11552` and `saguaro.sh`'s `raise_memlock` `saguaro.sh:13-25`
  untouched; `git diff` shows saguaro.py +46/-0). The one behavioural change beyond the feature itself is F1's
  test breakage on low-memlock boxes.
- **Locks, threads, stdout.** No new locks or threads; `tools/os_prep.py` has no `print()` - the readers capture
  subprocess output (`tools/os_prep.py:154-155,261-263,321`) and the verdicts return lines; all output goes
  through the existing `say`/`warn`/`ok`/`fail` helpers (`saguaro.py:11586-11591`), so line interleaving follows
  the house convention. The `fail` path exits the process (`setup.py:71-79`), stopping the setup as D-020 wants.
- **Generated file.** `serve/qfn_engine.py` and everything under `engines/` and `serve/`: 0-line diff
  (`git diff --name-only` lists only CHANGELOG.md, REPORT-p11-os-prep.md, saguaro.py, tools/os_prep.py,
  tools/test_os_prep.py) - no source+generator concern.
- **Tests.** `python -m unittest tools.test_os_prep -v` (the plan's named module, run once): 46 tests, OK. The
  per-step counts the report claims (28 -> 38 -> 46) verified against the commits
  (`git show <c>:tools/test_os_prep.py | grep -c "def test_"`). No existing test file is changed or weakened by
  the diff (the diff touches no test file). F1's three broken tests identified by tracing and confirmed by probe.
- **Paths and secrets.** The new code reads only OS state - rlimit, `/proc/self/cgroup`, `systemctl`, `sysctl`,
  `vswhere`, and system env (`NOTIFY_SOCKET`, `INVOCATION_ID`, `ProgramW6432`, `ProgramFiles`,
  `ProgramFiles(x86)`; grep-verified) - no `SAGUARO_*` env read, consistent with the report's `check_env_ban`
  claim and `tools/test_engine_env_names.py:20` (TREES = src/include/tests, tools/ not covered). No secrets in
  the diff. This review stayed inside the worktree: relative paths only, no `cd`, no `..`, no `/tmp`, no `/opt`
  (except the sanctioned venv python), no other `/data/llm` folder; the probe lives under gitignored `scratch/`.
- **Commits.** One per numbered step plus the report, each touching only its named files (`git show --stat`
  verified), no `git add -A`, no attribution lines (grep over all 5 commit bodies: clean). The report is
  force-added past the shared exclude - the house way (O4).

## Plan conformance

PLAN-p11-os-prep.md's numbered items and its trailing requirements; the plan names ref/DECISIONS.md D-020,
D-021 and ref/PLAN-migration.md P11 item 5 (lines 319-320) as the binding source. No PLAN-UPDATE / RCA is named
by the plan.

| item | status | evidence |
|------|--------|----------|
| 1. Linux: check both the shell's and the systemd unit's LimitMEMLOCK when the install runs under a unit, print the exact fix for each (limits.conf line, unit drop-in); dedicated refuses to start without it, shared warns | done | `75b50c3758`; verdict `tools/os_prep.py:83-122` (both limits under a unit, each short figure with its own fix, `:107-119`), reader `:125-158`, parsers `:48-74`; tests `tools/test_os_prep.py:22-109,222-247`; 28 tests at the step, 46 now, all pass (ran) |
| 2. Windows: the lock-pages privilege check (SeLockMemoryPrivilege) with the fix; the VS clang-cl component check (D-021) with how to add it | done | `3e4a4e14cc`; lock-pages verdict `tools/os_prep.py:162-179` + reader `:182-217`; clang verdict `:224-245` + readers `:248-279`; tests `tools/test_os_prep.py:112-174` |
| 3. Mac: the wired-memory limit (iogpu.wired_limit_mb) read and reported against the plan's need | done | `8c25b5d28e`; verdict `tools/os_prep.py:283-312`, reader `:315-329`; tests `tools/test_os_prep.py:177-219` |
| Each as a pure function with a fake-OS test; the setup and `--check` call them | done (see F1) | verdicts pure - state in, `{"status","lines"}` out, no I/O (`tools/os_prep.py:83,162,224,283`); 46 fake-OS tests pass (ran); setup call `saguaro.py:8416`, `--check` call `saguaro.py:15778` - but F1: the setup call breaks 3 existing tests on this box until they carry the gate |
| CHANGELOG bullet for the next 1.4 beta | done | `48ac595c6b`; `CHANGELOG.md:22-38` - the new `### Saguaro 1.4 beta (unreleased)` section, two bullets; the three-part version pin unaffected (verified: top match `1.3.10` == `VERSION`; `serve/test_update.py:117`) |
| REPORT-p11-os-prep.md untracked | deviated (disclosed) | committed `83697113de`, force-added past the shared exclude (house way; int-14b precedent `edc1808e66`); the report exists and is complete - see O4 |
| D-020 (`ref/DECISIONS.md:34`): setup prepares the OS - LimitMEMLOCK, the Windows lock-pages check, the Mac wired-limit offer; a failed dedicated pin stops with the numbers and the fix | done | items 1-3 above; the refusal stops the setup with numbers and fix (`saguaro.py:11582-11588`; test `tools/test_os_prep.py:298-312`). "The load check confirms" is the engine-side load check (P3/P5), outside this task's scope - disclosed (report open question 2) |
| D-021 (`ref/DECISIONS.md:35`): setup checks VS's clang component | done | `tools/os_prep.py:220-279` (vswhere `-requires` the component id, then the `VC\Tools\Llvm\x64\bin\clang-cl.exe` path; standalone LLVM noted; how to add either); `CHANGELOG.md:36-38` |
| ref/PLAN-migration.md P11 item 5 (lines 319-320): OS preparation for dedicated mode + the VS clang component check | done | the union of the rows above |

Rules checked: MEM-11, PLAT-5, PLAT-7 (`ref/SPEC-saguaro.md` - the brief's `plans/arch-next/SPEC-saguaro.md` is absent from this worktree); D-020, D-021 (`ref/DECISIONS.md`) as the plan names them.

## GPU work owed to the manager

None for this change: it is setup-side Python - no GPU code built, no engine run, no card-side check exists or
was run (the report says the same, `REPORT-p11-os-prep.md:87-99`; this review ran no GPU anything either). What
is owed to real machines is OS-side, and the report lists it - repeated here for the manager: the Windows ctypes
token walk (OpenProcessToken / GetTokenInformation / LookupPrivilegeNameW) and the vswhere component id +
`clang-cl.exe` path (`REPORT-p11-os-prep.md:92-95`); the Mac `sysctl -n iogpu.wired_limit_mb` reading (`:96`);
the Linux under-unit detection (`NOTIFY_SOCKET`/`INVOCATION_ID`, `/proc/self/cgroup`, `systemctl show`)
end-to-end on a service host (`:97-99`).

## Review hygiene

REVIEW-RESULT.md is the only file written and the only file committed (force-added past the shared
`info/exclude` that names it, line 42, the house way); no code edited. No GPU, no engine, no `nvidia-smi`; every
path inside the worktree, relative only (no `cd`, no `..`, no `/tmp`, no `/opt` except the sanctioned venv
python, no other `/data/llm` folder); the plan's test module run once, one at a time; scratch files under
`scratch/` (the F1 probe); no sub-agents; no questions asked (unattended); no `git stash`, no `pkill -f` /
`pgrep -f`, no `git add -A`; no attribution lines.