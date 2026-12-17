# REVIEW-RESULT.md - p11-os-prep re-review (read-only; this file is the only one written)

MERGE-WITH-NITS

Review of `git diff 8136ddd99080d235aed6b12d7c31070089edbab7..HEAD` (branch `saguaro/q1-p11-os-prep`, HEAD
`e8121fe941`; 10 commits) against `PLAN-p11-os-prep.md` and `REPORT-p11-os-prep.md`. This is a re-review after
the fix pass over the previous REVIEW-RESULT.md (verdict FIX-FIRST on one blocking finding): the range now also
holds the previous review itself (`c676184434`), the three fix commits (`fa71aaf5fe` F1, `7b47438eed` N1,
`258c988cc0` N2) and `FIX-REPORT.md` (`e8121fe941`). Working tree clean. All runs CPU-only and inside the
worktree: the plan's test module `tools/test_os_prep.py` (46 tests, OK - run once), `py_compile` of the five
touched Python files (clean), the CHANGELOG version-pin regex (top match `1.3.10` == `VERSION`),
`git check-ignore --no-index` for the shared exclude lines, and a reading of every fix commit and every test the
diff touches. No GPU: no CUDA/HIP build, no engine binary, no `nvidia-smi`, no GPU test run.

## Verdict

**MERGE-WITH-NITS.** Every plan item is implemented and committed. The previous round's one blocking finding (F1
- the new gate breaking 3 existing tests on this box's 8192 KiB hard memlock) is fixed soundly (`fa71aaf5fe`):
the tests now carry the gate as scenery, their assertions are unchanged - nothing weakened, no test turned from
answered to refused - and the production behaviour is untouched. N1 and N2 are fixed and verified. The new
verdict logic is correct and well tested (46/46 pass, ran here). The generated file is untouched. One new
cosmetic nit (N3: a multi-line refusal's fail() headline) and the carried observations O1-O6 (unchanged by the
fix pass, each with a disclosed reason; O1's shared-host confirmation and the full tools-suite run are the
manager's).

## The fix pass, verified

- **F1 (the previous round's blocker) - fixed, `fa71aaf5fe`, verified by reading.** The three tests the review
  named (`tools/test_maya_parallel.py:123` deepseek, `:130` minimax; `tools/test_maya_metal.py:104` gguf-once)
  now patch `maya.os_prep_check` (`:125`, `:132`, `:109`) because the gate is scenery in tests whose subject is
  the parallel gate and the gguf-once write; a fourth test the review did not name
  (`tools/test_maya_parallel.py:137`, patched at `:140`) is carried too - it had passed on this box only for the
  wrong reason (the os_prep `SystemExit` stood in for the parallel refusal it means to pin), and with the gate
  patched the exit is again `check_parallel`'s (`saguaro.py:8422`), so it keeps its meaning on every box. **No
  assertion weakened**: `setup.assert_called_once()`, `assertRaises(SystemExit)` + `setup.assert_not_called()`,
  `wc.call_count == 1` + the args check are all unchanged; the patch removes an unrelated gate, it does not relax
  a subject assertion - the brief's "weakened assertion / answered-to-refused" FIX-FIRST trigger does not apply.
  Production behaviour is untouched: the gate still sits in `_set_up` (`saguaro.py:8424`) and refuses per D-020.
  Every other `set_up` caller traced and confirmed unaffected: `tools/test_setup_server_settings.py` patches
  `_set_up` whole (`:42`, `:133`), `tools/test_maya_import.py` patches `set_up` whole (`:243`),
  `tools/test_maya_models.py`'s restart tests call `maya.start` directly (`:152`), the family `set_up_*` tests
  call the family functions. The two `--check` main() tests (`tools/test_maya_metal.py:76`,
  `tools/test_maya_hip.py:724`) reach the new `os_prep_check(..., stop=False)` call (`saguaro.py:15786`): it
  never exits and neither test asserts stdout - safe; `tools/test_maya_quants.py:253`'s unknown-model subprocess
  exits 2 at `model_option`'s `ap.error` (`saguaro.py:15592-15594`) before the `--check` branch. No new failure
  mode from the N2 helper in the repaired tests: `setup_family({"installer": {"family": "deepseek"}})` etc.
  short-circuits (`saguaro.py:3042-3043`), so the tests' namespaces - which carry no `backend` attribute - never
  reach `configs()`/`a.backend`; `family_of({})` == "glm" short-circuits the metal test too. The fix's own test
  runs are disclosed (`FIX-REPORT.md:75-89`: `tools.test_maya_parallel` 16 OK, `tools.test_maya_metal` 28 OK,
  `tools.test_os_prep` 46 OK, `py_compile` clean) - a disclosed widening of "the plan's test modules" with the
  sound reason that a fix to tests cannot be verified without running them; this review ran the plan's module
  itself (46 OK) and traced the rest - the full tools-suite run remains the manager's (O6).
- **N1 - fixed, `7b47438eed`, verified.** The Credits continuation is back to its original 3-space indent
  (`CHANGELOG.md:20`); the CHANGELOG diff against base is now purely additive (`git diff --numstat`: 17
  insertions, 0 deletions); the version pin is untouched (top match `1.3.10` == `VERSION`; the `1.4 beta` heading
  does not match the three-part regex at `serve/test_update.py:117` - verified by running the regex itself).
- **N2 - fixed, `258c988cc0`, verified.** The re-derivation `_set_up` already did moves into
  `setup_prev_for(a, family, prev)` (`saguaro.py:3038-3045`) - the expression verbatim - and both call sites use
  it: `_set_up` (`saguaro.py:8423`, behaviour identical) and `--check` (`saguaro.py:15786`), so the OS-prep mode
  now reads the checked family's own `ram_budget_gib` instead of whichever config was most recent. The rest of
  the `--check` branch still uses `prev = read_json(have[0])` as at base - the previous review scoped N2 to the
  mode reading only, and FIX-REPORT discloses the rest (`FIX-REPORT.md:47-48`). `a.backend` exists on main()'s
  namespace; an empty or patched `configs()` is safe (the generator's `{}` default).
- **O1-O6 - unchanged, each with a disclosed reason (`FIX-REPORT.md:49-73`); the reasons are sound.** O1's fix
  direction (wiring `memory_mode` into the setup) is a P5 feature beyond this plan; O3's exit-code change would
  alter `--check`'s contract; O6's full-suite run is the manager's.

## Findings

### Blocking

None.

### Nits

- **N3 (the multi-line refusal's fail() headline, cosmetic - new code, `saguaro.py:11590-11597`).** On a refuse
  with lines from more than one verdict, `fail(lines[-1])` (`saguaro.py:11596`) headlines the LAST merged line.
  Windows dedicated with both problems present - the lock-pages right refused (`tools/os_prep.py:162-179`,
  refuse, first) and clang-cl absent (`:224-245`, warn, last) - merges to status refuse with lines
  [lock-pages, clang], so the failure headline (and `UI.fail`'s show-until-read message, `setup.py:71-73`) is
  the warn-status clang line, not the refuse verdict's line. Same shape for the Linux under-unit two-figure case
  (`tools/os_prep.py:107-117`, one verdict, two lines: the shell line headlines the unit line). Cosmetic only:
  every line still prints (`saguaro.py:11594-11595` in `[X]` style, then `fail`'s own), both fixes are said,
  exit 1 is right, and the single-verdict cases - the common ones - headline correctly. If the manager wants the
  refuse verdict's last line as the headline (or the warn lines said after the refusal), it is a small change in
  `os_prep_check`; left as a nit, not a blocker.

### Observations (carried from the previous round; unchanged by the fix pass, for the manager)

- **O1 (mode derivation vs MEM-11's shared hosts).** MEM-11 (`ref/SPEC-saguaro.md:59`): "Paul, mortar and
  mangonel are shared machines and run shared mode." `os_prep_mode` (`saguaro.py:11568-11576`) derives the mode
  from the RAM budget's shape because `memory_mode` is not yet wired into the setup; if a shared host runs setup
  with no RAM budget picked and a low memlock, the gate treats it as dedicated and refuses. Disclosed stopgap
  (report open question 1; FIX-REPORT: wiring it is a P5 feature). The manager should confirm the three hosts'
  configs pick a RAM budget (or their memlock is unlimited) so a shared host is never refused.
- **O2 (readers untested off-platform, disclosed).** The verdicts are pure and fake-tested (46 tests); the
  readers (`tools/os_prep.py:125,182,248,315`) run only on their real OS - the plan's requirement ("a pure
  function with a fake-OS test") is met. What each real machine owes is listed under "GPU work owed to the
  manager".
- **O3 (`--check` exits 0 on a refusal, disclosed).** `saguaro.py:11591-11592`: a refusal is reported as a warn
  line and the run goes on; the plan does not require otherwise; whether `--check` should exit non-zero is the
  manager's call.
- **O4 (the report is committed; the plan's last line says "untracked", disclosed).** Committed (`83697113de`),
  force-added past the shared `info/exclude` (`git check-ignore --no-index` confirms the line; house way, int-14b
  precedent `edc1808e66`); the coder's task directed the commit; the report exists and is complete - a skipped
  item this is not (report open question 6).
- **O5 (ordering, disclosed, cosmetic).** The verdict lines print in `_set_up` before the family's step-1 header
  (`check_pc`, `saguaro.py:8445`) because `check_pc` does not see the config before (report open question 4).
- **O6 (no test drives the real `_set_up` -> real `os_prep_check` refusal end to end).** The wiring tests
  (`tools/test_os_prep.py:283-326`) patch `OP.os_prep_status`; the repaired tests patch `maya.os_prep_check`.
  The full tools-suite run - which would catch any further gate/test collision on this box - is the manager's.

## Checks performed (with the results)

- **Correctness.** Re-traced the verdict logic end to end (the module and its tests are unchanged since the
  previous round: `git diff c676184434..HEAD -- tools/os_prep.py tools/test_os_prep.py` is empty) and found it
  sound: the unit fallback and the two-fixes logic (`tools/os_prep.py:107-119`, incl. the UNLIMITED-vs-short-
  rlimit branch, tested at `tools/test_os_prep.py:95-99`), the cgroup v1/v2 parser (`:48-59`), the systemctl
  bytes/infinity parser (`:62-74`), the Windows ctypes token walk with the handle closed in a `finally`
  (`:182-217`), the merge's worst-status-wins (`:333-343`), the platform dispatch (`:346-364`). The 8 GiB need
  matches qfn_fit's floor (`tools/qfn_fit.py:214`: `tier = max(8, ...)`) and `saguaro.sh`'s 8388608 KiB figure
  (`saguaro.sh:20-21`). `_llvm_clang_cl` (`tools/os_prep.py:272-279`) matches `find_clang_cl`'s ProgramW6432-
  first rule (`saguaro.py:3382-3394` - verified side by side). The N2 helper is the `_set_up` rule verbatim. No
  correctness bug found.
- **Feature-OFF / unchanged paths.** There is no OFF switch; when there is nothing to say, `os_prep_check`
  returns without printing (`saguaro.py:11588-11589`, pinned by `tools/test_os_prep.py:283-288`), and on a box
  with an unlimited or sufficient limit the Linux and Windows lock-pages verdicts are silent ok. The diff is
  additive apart from the behaviour-preserving `_set_up` re-derivation move (saguaro.py +58/-3; the -3 is the
  inline rule moved verbatim into `setup_prev_for`); `memlock_tier_warn` (`saguaro.py:11543-11560`) and
  `saguaro.sh`'s `raise_memlock` (`saguaro.sh:13-25`) are untouched. The Mac's informational line when the wired
  limit is unset is the feature (D-020's offer), not an OFF-path change. The F1-class breakage (tests failing on
  low-memlock boxes) is repaired.
- **Locks, threads, stdout.** No new locks or threads; `tools/os_prep.py` has no `print()` - the readers capture
  subprocess output (`tools/os_prep.py:154-155,261-263,321`) and the verdicts return lines; all output goes
  through the existing `say`/`warn`/`ok`/`fail` helpers (`setup.py:43-79`, imported at `saguaro.py:96`), so line
  interleaving follows the house convention; `fail` exits the process (`setup.py:71-79`), stopping the setup as
  D-020 wants.
- **Generated file.** `serve/qfn_engine.py` and everything under `engines/` and `serve/`: 0-line diff
  (`git diff --name-only` lists only CHANGELOG.md, FIX-REPORT.md, REPORT-p11-os-prep.md, REVIEW-RESULT.md,
  saguaro.py, tools/os_prep.py, tools/test_maya_metal.py, tools/test_maya_parallel.py, tools/test_os_prep.py) -
  no source+generator concern.
- **Tests.** `python -m unittest tools.test_os_prep -v` (the plan's named module, run once): 46 tests, OK. The
  per-step counts the report claims (28 -> 38 -> 46) verified against the commits
  (`git show <c>:tools/test_os_prep.py | grep -c "def test_"`: 28, 38, 46, 46 at HEAD). The diff changes no
  assertion anywhere: the fix commits add patches to four tests and touch nothing else in them (verified line by
  line). The four repaired tests keep their subjects and, with the gate patched, reach them on this box (traced
  under "The fix pass" above).
- **Paths and secrets.** The new code reads only OS state - rlimit, `/proc/self/cgroup` (read-only),
  `systemctl`/`sysctl`/`vswhere` subprocesses (output captured), and system env (`NOTIFY_SOCKET`,
  `INVOCATION_ID`, `ProgramW6432`, `ProgramFiles`, `ProgramFiles(x86)` - grep-verified; no `SAGUARO_*` read,
  consistent with the report's `check_env_ban` claim and `tools/test_engine_env_names.py`'s TREES =
  src/include/tests); nothing writes anywhere in `tools/os_prep.py`; no secrets in the diff. This review stayed
  inside the worktree: relative paths only, no `cd`, no `..`, no `/tmp`, no `/opt` (except the sanctioned venv
  python), no other `/data/llm` folder; the previous round's probe remains under gitignored `scratch/` (unused
  here).
- **Commits.** One per plan step, plus the report, the previous review, the three fixes and the FIX-REPORT -
  each touching only its named files (`git show --stat` verified for all fix-pass commits), no `git add -A`, no
  attribution lines (grep over all 10 commit bodies: 0 matches).

## Plan conformance

PLAN-p11-os-prep.md's numbered items and its trailing requirements; the plan names ref/DECISIONS.md D-020,
D-021 and ref/PLAN-migration.md P11 item 5 (`:321-322`) as the binding source. No PLAN-UPDATE / RCA is named by
the plan.

| item | status | evidence |
|------|--------|----------|
| 1. Linux: check both the shell's and the systemd unit's LimitMEMLOCK when the install runs under a unit, print the exact fix for each (limits.conf line, unit drop-in); dedicated refuses to start without it, shared warns | done | `75b50c3758`; verdict `tools/os_prep.py:83-122` (both limits under a unit, each short figure with its own fix, `:107-119`), reader `:125-158`, parsers `:48-74`; tests `tools/test_os_prep.py:22-109,222-247`; 46 tests pass (ran) |
| 2. Windows: the lock-pages privilege check (SeLockMemoryPrivilege) with the fix; the VS clang-cl component check (D-021) with how to add it | done | `3e4a4e14cc`; lock-pages verdict `tools/os_prep.py:162-179` + reader `:182-217`; clang verdict `:224-245` + readers `:248-279`; tests `tools/test_os_prep.py:112-174` |
| 3. Mac: the wired-memory limit (iogpu.wired_limit_mb) read and reported against the plan's need | done | `8c25b5d28e`; verdict `tools/os_prep.py:283-312`, reader `:315-329`; tests `tools/test_os_prep.py:177-219` |
| Each as a pure function with a fake-OS test; the setup and `--check` call them | done | verdicts pure - state in, `{"status","lines"}` out, no I/O (`tools/os_prep.py:83,162,224,283`); 46 fake-OS tests pass (ran); setup call `saguaro.py:8424`, `--check` call `saguaro.py:15786`; the previous round's F1 (the setup call breaking 3 existing tests on this box) is repaired in `fa71aaf5fe` - verified above |
| CHANGELOG bullet for the next 1.4 beta | done | `48ac595c6b` + `7b47438eed` (the unrelated whitespace restored; the diff against base is purely additive, 17/0); `CHANGELOG.md:22-37` - the `### Saguaro 1.4 beta (unreleased)` section, two bullets; the three-part version pin unaffected (verified: top match `1.3.10` == `VERSION`; `serve/test_update.py:117`) |
| REPORT-p11-os-prep.md untracked | deviated (disclosed) | committed `83697113de`, force-added past the shared exclude (house way; int-14b precedent `edc1808e66`); the coder's task directed the commit; the report exists and is complete - see O4 |
| D-020 (`ref/DECISIONS.md:34`): setup prepares the OS - LimitMEMLOCK, the Windows lock-pages check, the Mac wired-limit offer; a failed dedicated pin stops with the numbers and the fix | done | items 1-3 above; the refusal stops the setup with numbers and fix (`saguaro.py:11590-11597`; test `tools/test_os_prep.py:298-312`). "The load check confirms" is the engine-side load check (P3/P5), outside this task's scope - disclosed (report open question 2) |
| D-021 (`ref/DECISIONS.md:35`): setup checks VS's clang component | done | `tools/os_prep.py:220-279` (vswhere `-requires` the component id, then the `VC\Tools\Llvm\x64\bin\clang-cl.exe` path; standalone LLVM noted; how to add either); `CHANGELOG.md:34-37` |
| ref/PLAN-migration.md P11 item 5 (`:321-322`): OS preparation for dedicated mode + the VS clang component check | done | the union of the rows above |

Rules checked: MEM-11, CTX-7, PLAT-5, PLAT-7 (`ref/SPEC-saguaro.md` - the brief's `plans/arch-next/SPEC-saguaro.md` is absent from this worktree); D-020, D-021 (`ref/DECISIONS.md:34-35`) and ref/PLAN-migration.md P11 item 5 (`:321-322`) as the plan names them.

## GPU work owed to the manager

None for this change: it is setup-side Python and test edits - no GPU code built, no engine run, no card-side
check exists or was run (the report and FIX-REPORT say the same; this review ran no GPU anything either). What
is owed to real machines is OS-side, and the report lists it - repeated here for the manager: the Windows ctypes
token walk (OpenProcessToken / GetTokenInformation / LookupPrivilegeNameW) and the vswhere component id +
`clang-cl.exe` path (`REPORT-p11-os-prep.md:92-95`); the Mac `sysctl -n iogpu.wired_limit_mb` reading (`:96`);
the Linux under-unit detection (`NOTIFY_SOCKET`/`INVOCATION_ID`, `/proc/self/cgroup`, `systemctl show`)
end-to-end on a service host (`:97-99`). Plus the manager's own items: the full tools-suite run (O6) and O1's
confirmation of the three shared hosts.

## Review hygiene

REVIEW-RESULT.md is the only file written and the only file committed (force-added past the shared
`info/exclude` that names it - `git check-ignore --no-index` confirms it and FIX-REPORT.md are ignored there,
the house way); no code edited. No GPU, no engine, no `nvidia-smi`; every path inside the worktree, relative
only (no `cd`, no `..`, no `/tmp`, no `/opt` except the sanctioned venv python, no other `/data/llm` folder);
the plan's test module run once, one at a time; no sub-agents; no questions asked (unattended); no `git stash`,
no `pkill -f` / `pgrep -f`, no `git add -A`; no attribution lines.