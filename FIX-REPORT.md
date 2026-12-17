# FIX-REPORT.md — the fix pass over REVIEW-RESULT.md (p11-os-prep)

Branch `saguaro/q1-p11-os-prep`. REVIEW-RESULT.md's verdict was **FIX-FIRST** on one blocking finding (F1) plus
two nits (N1, N2) and six observations for the manager (O1–O6). This pass fixes F1, N1 and N2 — each in its own
commit — and explains why each observation is left to the manager. CPU-only throughout: no GPU, no engine build,
no `nvidia-smi`, no path outside the worktree, scratch files only under `scratch/`. FIX-REPORT.md is force-added
past the shared `info/exclude`'s `FIX-REPORT.md` line (line 43) — the house way the review and the plan's report
were committed (REVIEW-RESULT.md's O4; int-14b precedent `edc1808e66`).

## Commits of this pass

| commit | finding | files |
|--------|---------|-------|
| `fa71aaf5fe` | F1 — the three existing setup tests carry the OS-preparation gate | `tools/test_maya_parallel.py`, `tools/test_maya_metal.py` |
| `7b47438eed` | N1 — the CHANGELOG's unrelated whitespace restored | `CHANGELOG.md` |
| `258c988cc0` | N2 — `--check`'s OS-prep mode reads the checked family's own config | `saguaro.py` |

## Finding → what changed (or why not)

- **F1 (blocking) — fixed, `fa71aaf5fe`.** The new gate `os_prep_check` in `_set_up` (saguaro.py:8416) reads the
  mode from `os_prep_mode`, which returns "dedicated" when neither the args nor `prev["installer"]` carries
  `ram_budget_gib`; on this box (hard `ulimit -l` = 8192 KiB, re-verified) dedicated refuses, and
  `sys.exit(1)` fired before three existing tests reached their subject. The review's fix direction — carry the
  gate in those tests — is what I did: each of `test_setup_takes_parallel_for_deepseek` and
  `test_setup_takes_parallel_for_minimax` (tools/test_maya_parallel.py) and `test_set_up_writes_the_gguf_once`
  (tools/test_maya_metal.py) now patches `maya.os_prep_check`, because the OS-preparation gate is scenery in
  tests whose subject is the parallel gate and the gguf-once write, not the OS's room to pin. I also patched it
  in `test_setup_rejects_parallel_before_a_setup_of_a_family_without_it` (tools/test_maya_parallel.py:132, not
  named by the review): it passed on this box only for the wrong reason — the os_prep `SystemExit` stood in for
  the parallel refusal it means to pin — and with the gate patched the exit is again `check_parallel`'s, so the
  test keeps its meaning on every box, low-memlock or not. The production behaviour is untouched (the review
  confirms it is per D-020); only the tests changed. The other `set_up` callers were checked and are unaffected:
  `tools/test_setup_server_settings.py` patches `_set_up` whole, `tools/test_setup_intel.py` fails at the intel
  check before the gate, and the family `set_up_ds4`/`set_up_hy4`/`set_up_ik2`/`set_up_ling`/`set_up_qfn`/...
  tests call the family function directly, never the dispatcher. Verified: `tools.test_maya_parallel` 16 OK,
  `tools.test_maya_metal` 28 OK — see "Test runs" below for why these two modules were run beyond the plan's.
- **N1 — fixed, `7b47438eed`.** The Credits bullet's continuation line is back to its original 3-space indent;
  the re-indent was unrelated to the feature (rendering identical either way, the review's `cat -A` verified).
  The CHANGELOG diff against base `8136ddd990` is now purely additive (0 deletions, re-verified), and the
  version pin is untouched (the 1.3.10 line was not edited).
- **N2 — fixed, `258c988cc0`.** `--check` passed `prev = read_json(have[0])` — the most recent config, which
  with several families installed may belong to another family — so `os_prep_mode` could read the wrong family's
  `ram_budget_gib` and report the other mode. The re-derivation `_set_up` already did (the most recent config of
  the chosen family on this backend, else `{}`) moves into a new helper `setup_prev_for(a, family, prev)` beside
  `setup_family` (saguaro.py:3038), and both call sites use it: `_set_up`'s inline rule is replaced by the helper
  (identical behaviour) and `--check`'s `os_prep_check(a, setup_prev_for(a, fam, prev), stop=False)` is now
  family-correct. The rest of the `--check` branch keeps using `prev` as before — the review notes it does the
  same today and the nit is about the mode reading only.
- **O1 (mode derivation vs MEM-11's shared hosts) — not changed; the manager's confirmation.** This is not a
  defect of the change (the review says so): `memory_mode` is not yet wired into the setup — only seeded in the
  settings schema — so the RAM-budget shape is the disclosed stopgap until P5 wires dedicated mode as a
  first-class mode. Wiring `memory_mode` here would be a feature change beyond this plan's scope. What is owed
  is the manager's check: confirm Paul's, mortar's and mangonel's configs pick a RAM budget (or their memlock is
  unlimited) so a shared host is never refused.
- **O2 (readers untested off-platform) — not changed; owed to real machines, as disclosed.** The verdicts are
  pure and fake-tested (46 tests); the readers run only on their real OS, which is what the plan asked for
  ("a pure function with a fake-OS test"). The list of what each real machine owes is under "GPU / real-machine
  work owed to the manager" below.
- **O3 (`--check` exits 0 on a refusal) — not changed; the manager's call.** The plan does not require
  otherwise (`--check` reports and goes on, which is what `stop=False` exists for). Changing the exit code would
  alter `--check`'s contract for every caller; left as disclosed.
- **O4 (the plan's report is committed although the plan says "untracked") — not changed; house way.** The plan
  line is the shared `info/exclude`'s `REPORT-*.md` pattern, and the task's own direction is to commit; int-14b's
  report was committed the same way and passed its review. The deviation is disclosed in the report's open
  question 6; nothing to fix in code.
- **O5 (verdict lines print before step 1's header) — not changed; cosmetic.** `check_pc` does not see the config
  before step 1, so the gate cannot print after its header without moving the gate or threading the config
  earlier — both larger changes than the nit, and the review marks it cosmetic and disclosed.
- **O6 (the wiring tests' blind spot) — partly addressed by F1's fix; the rest is the manager's suite run.** The
  three repaired tests now exercise the real `_set_up` integration past the gate (with the gate itself patched),
  which is the suite-safety coverage the review asked for at the test level. The review's stronger suggestion —
  a full tools-suite run after step 1 — is the manager's next run (this task runs only the modules named below);
  the F1 probe confirmed the breakage was exactly those three tests, all now fixed.

## Test runs (CPU-only, one module at a time)

The plan names one module: `tools/test_os_prep.py`. I ran it (46 OK) plus the two modules the F1/N2 fixes touch
— `tools.test_maya_parallel` (16 OK) and `tools.test_maya_metal` (28 OK) — because a fix to tests cannot be
verified without running them, and they are the direct confirmation of F1; both are CPU-only and each was run
alone. This is a deliberate, disclosed widening of "the plan's test modules": the alternative was committing an
unverified fix to the very tests the review says are broken. No other module was run; the full tools suite (the
review's and O6's ask) is left to the manager, who should now see these three tests green on this box.

- `tools.test_maya_parallel` — 16 tests, OK (after F1, and again after N2 since `_set_up` changed).
- `tools.test_maya_metal` — 28 tests, OK (after F1, and again after N2; its `--check` `main()` test exercises
  the new `setup_prev_for` call).
- `tools.test_os_prep` (the plan's module) — 46 tests, OK (after N2; the fix touches no os_prep code, this is
  the regression pin).
- `py_compile saguaro.py` — clean (after N2).

## GPU / real-machine work owed to the manager

None for this change itself — it is setup-side Python and test edits: no GPU code was built, no engine run, no
`nvidia-smi`, and no card-side check exists or was run (the plan's report says the same). What is owed:

- **The full tools-suite run** (the review's F1 direction and O6): this pass fixed and verified the three tests
  it named, but the manager's run is the proof the suite is green on this box (hard memlock 8192 KiB).
- **O1's confirmation**: Paul's, mortar's and mangonel's configs pick a RAM budget, or their memlock is
  unlimited, so the new gate never refuses a MEM-11 shared host.
- **The OS-side readers on real machines** (as REPORT-p11-os-prep.md lists): the Windows ctypes token walk
  (OpenProcessToken / GetTokenInformation / LookupPrivilegeNameW) and the vswhere component id +
  `clang-cl.exe` path; the Mac `sysctl -n iogpu.wired_limit_mb` reading; the Linux under-unit detection
  (`NOTIFY_SOCKET`/`INVOCATION_ID`, `/proc/self/cgroup`, `systemctl show`) end-to-end on a service host.

## Rules checked

No GPU, no engine, no `nvidia-smi`; worktree containment (relative paths only, no `cd`, no `..`, no `/tmp`, no
`/opt` except the sanctioned venv python, no other `/data/llm` folder); scratch files under `scratch/` (none
needed by this pass — the review's `scratch/probe_os_prep.py` already confirmed F1 empirically and is gitignored);
named-path commits, no `git add -A`; no `git stash`, no `pkill -f` / `pgrep -f`; test modules run one at a time
(the two beyond the plan's are disclosed above); `serve/qfn_engine.py` untouched (the diff of this pass touches
only the two test files, CHANGELOG.md and saguaro.py); no sub-agents; no questions asked (unattended); no
attribution lines; the plan's test module run once.