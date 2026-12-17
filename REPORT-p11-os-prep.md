# REPORT-p11-os-prep — P11 item 5: OS preparation checks for dedicated mode (D-020) + the VS clang check (D-021)

Branch `saguaro/q1-p11-os-prep`, base int-14b (`8136ddd990`). Every step of `PLAN-p11-os-prep.md` is
committed; the working tree is clean. CPU-only throughout — no GPU, no engine build, no `nvidia-smi`, no path
outside the worktree. The plan's note "REPORT-p11-os-prep.md untracked" is the shared `info/exclude`'s
`REPORT-*.md` line; the task directs the commit, so this file is force-added past it, the house way.

## Summary

- **New module `tools/os_prep.py`**: the three OS preparation checks as **pure verdict functions** (state in,
  `{"status", "lines"}` out — no I/O), each with a thin reader that takes the real OS's state:
  - **Linux** (D-020): `linux_memlock_verdict` judges the memory-lock limit the install actually runs with —
    the systemd unit's `LimitMEMLOCK` when the install runs under a unit (from `systemctl show -p
    LimitMEMLOCK`, falling back to the process's own rlimit, which IS that limit under a unit), the shell's hard
    `ulimit -l` otherwise — against the smallest pinned tier every plan must clear (8 GiB, qfn_fit's floor; the
    same figure `saguaro.sh`'s `raise_memlock` says once). Under a unit **both** limits are checked and each
    short figure gets its own exact fix: the `"<user> - memlock unlimited"` `/etc/security/limits.conf` line
    (then log out and in), or the `/etc/systemd/system/<unit>.d/90-saguaro-memlock.conf` drop-in with
    `LimitMEMLOCK=infinity` (then `daemon-reload` and restart). **Dedicated refuses, shared warns**; unlimited,
    at-or-above the need, unreadable or nothing to pin: ok, nothing said.
  - **Windows** (D-020 + D-021): `windows_lock_pages_verdict` — the "Lock pages in memory" right
    (`SeLockMemoryPrivilege`) is all-or-nothing, so `need_gib` only says whether anything is pinned; not held →
    refuse (dedicated) / warn (shared) with the secpol.msc › Local Policies › User Rights Assignment fix (and
    gpedit.msc's path for Pro and above). `windows_vs_clang_verdict` — which clang-cl compiles the engine's C++
    (D-021: clang-cl for ALL engine C++, MSVC only as nvcc's host compiler): Visual Studio's "Clang compiler for
    Windows" component (vswhere `-requires Microsoft.VisualStudio.Component.VC.Llvm.Clang`, then
    `VC\Tools\Llvm\x64\bin\clang-cl.exe`) is ok naming it; standalone LLVM alone is ok noting the component is
    not installed and how to add it (VS Installer › Modify › Individual components); neither is warn with how to
    add either.
  - **Mac** (D-020): `mac_wired_limit_verdict` — `iogpu.wired_limit_mb` read and reported against the plan's
    need: at-or-above → ok reporting the reading; under → refuse (dedicated) / warn (shared) with
    `sudo sysctl iogpu.wired_limit_mb=<need in MiB>` (at once, resets at reboot; a LaunchDaemon makes it stick);
    unset → ok with an informational line carrying the same fix.
- **Wiring** (`saguaro.py`): `os_prep_mode` (the RAM budget's rule — `tools/ram_budget.py`: a picked budget is
  the shared mode; nothing picked, a big-RAM box never asked, runs dedicated) and `os_prep_check`, called by
  **the setup** (`_set_up`, before anything is built: a dedicated refusal stops it with the numbers and the fix
  — D-020: no silent fallback from a promise the box did not keep) **and by `--check`** (`stop=False`: the same
  verdicts reported, the run goes on, nothing changed). The need is `OS_PREP_NEED_GIB = 8.0` — the smallest tier
  every plan must clear; the plan's own tier stays `memlock_tier_warn`'s, which knows its size.
- **CHANGELOG**: a new `### Saguaro 1.4 beta (unreleased)` section (the tree had none) with the two bullets —
  the OS preparation checks and the Windows clang-cl line. The heading does not match
  `serve/test_update.py`'s three-part version pin (verified: the top match stays `1.3.10` == `VERSION`).

## Files

| file | change |
|------|--------|
| `tools/os_prep.py` | new: the three verdict functions + the parsers (`systemd_unit_name`, `unit_memlock_kib`) + the readers (`linux_memlock_state`, `windows_lock_pages_state`, `windows_vs_clang_state`, `mac_wired_limit_state`) + `merge_verdicts` / `os_prep_status` |
| `tools/test_os_prep.py` | new: 46 fake-OS tests |
| `saguaro.py` | +46: the `os_prep` import, `OS_PREP_NEED_GIB`, `os_prep_mode`, `os_prep_check`, the `_set_up` call, the `--check` call |
| `CHANGELOG.md` | +18/-1: the `### Saguaro 1.4 beta (unreleased)` section, two bullets |

## Commits (one per plan step)

| step | commit | what |
|------|--------|------|
| 1 (Linux memlock) | `75b50c3758` | the verdict + parsers + readers, the wiring, 28 tests |
| 2 (Windows) | `3e4a4e14cc` | the two verdicts + readers, the win32 branch, 10 more tests |
| 3 (Mac) | `8c25b5d28e` | the verdict + reader, the darwin branch, 8 more tests |
| 4 (CHANGELOG) | `48ac595c6b` | the 1.4 beta section |
| report | (this commit) | force-added past the shared exclude, the house way |

## Tests run and their results

Only the module the plan's item names (the fake-OS tests for the new functions), one at a time, after each
step — `python -m unittest tools.test_os_prep -v`:

- after step 1: **28 tests, OK** (the Linux verdict on handed state — unlimited / at-or-above / just-under /
  shared-warns / dedicated-refuses / under-a-unit both-limits cases with each fix; both parsers on fake cgroup
  and systemctl text; the merge; the wiring with a patched `os_prep_status` and faked `say`/`warn`/`ok`/`fail`)
- after step 2: **38 tests, OK** (+ the two Windows verdicts on handed state)
- after step 3: **46 tests, OK** (+ the Mac verdict on handed state)

Sanity checks (not test modules):

- `python3 -m py_compile saguaro.py tools/os_prep.py tools/test_os_prep.py` — clean.
- The real Linux reader on this box (hard limit 8192 KiB — the plan's field case): `os_prep_status('shared',
  8.0)` → warn with the limits.conf fix; `('dedicated', 8.0)` → refuse; `('dedicated', None)` → ok, nothing.
  The Mac and Windows readers answer `None` off their platform (no crash, nothing said).
- `python3 tools/check_env_ban.py` — rc 0, 3115 reads / 2262 pairs, unchanged: the new module reads no
  `SAGUARO_*` env (its env reads are `NOTIFY_SOCKET`, `INVOCATION_ID`, `ProgramW6432`, `ProgramFiles`,
  `ProgramFiles(x86)` — system vars, outside the ban's names), and `tools/test_engine_env_names.py`'s TREES
  (`src`, `include`, `tests`) do not cover `tools/`.
- The CHANGELOG version pin: `re.search(r"^### Saguaro (\d+\.\d+\.\d+)\b", ...)` still matches `1.3.10` ==
  `VERSION` (the `1.4 beta` heading does not match the three-part pattern).

## GPU work owed to the manager

**None.** This task builds no GPU code, runs no engine and touches no card — there is no CUDA/HIP build or
card-side check it owes. What IS owed to real machines (OS-side, not GPU):

- **Windows**: `windows_lock_pages_state`'s ctypes token walk (OpenProcessToken / GetTokenInformation /
  LookupPrivilegeNameW) and `windows_vs_clang_state`'s vswhere call (the component id
  `Microsoft.VisualStudio.Component.VC.Llvm.Clang` and the `VC\Tools\Llvm\x64\bin\clang-cl.exe` path) — both
  unverifiable off Windows; the verdicts they feed are fake-tested.
- **Mac**: `mac_wired_limit_state`'s `sysctl -n iogpu.wired_limit_mb` reading — unverifiable off macOS.
- **Linux under a systemd unit**: the under-unit detection (`NOTIFY_SOCKET` / `INVOCATION_ID`), the
  `/proc/self/cgroup` unit name and `systemctl show -p LimitMEMLOCK` — this box runs outside a unit, so only
  the parsers are exercised (on fake text); a service-host run should confirm the end-to-end reading.

## Open questions

1. **The mode's derivation is a stopgap.** `os_prep_mode` calls any picked RAM budget (the `--ram-budget-gib`
   arg or the config before's `installer["ram_budget_gib"]`) shared, and nothing-picked dedicated — the RAM
   budget menu's rule today. When P5 wires dedicated mode as a first-class mode (lock guaranteed RAM, reserve
   VRAM at load), the check should take the mode from it, not from the budget's shape.
2. **The need is the 8 GiB floor, not the plan's tier.** At check time (`_set_up`, before the family's plan
   exists) the tier is unknown, so the check judges the OS's room against the smallest tier every plan must
   clear; the plan's own tier stays `memlock_tier_warn`'s, which runs later with the size it knows. A dedicated
   install whose plan pins more than 8 GiB passes the OS gate and is still judged by the load-time check (P3/P5,
   D-020's "the load check confirms" — engine-side, out of this task's scope).
3. **`--check` reports a refusal as a warn line, exit 0** — consistent with `--check`'s "report, change nothing"
   contract; whether `--check` should exit non-zero on a dedicated refusal is the manager's call.
4. **Ordering in the setup**: the verdict lines print in `_set_up` before the family's step 1 header
   (`check_pc`), because `check_pc` does not see the config before. Cosmetic; moving them into step 1 would
   need the mode plumbed through `check_pc`.
5. **`saguaro.sh`'s `raise_memlock` still says its own one-line warning at start** (the plan's "today's setup
   only prints" is that line). The new setup-time check complements it — unit-aware, mode-driven, and a gate —
   so on a box with a low hard limit both can be seen: the script's per-start shell warning and the setup's
   verdict. Not a contradiction; folding the script's line into the new check would lose the per-start signal.
6. The plan's "REPORT-p11-os-prep.md untracked" vs the task's "commit it": committed (force-added past the
   shared exclude, the house way); flagged here as the plan's own note disagrees.

## Rules checked

No GPU, no CUDA/HIP test binary, no engine, no `nvidia-smi`; every path inside the worktree (relative only, no
`cd`, no `..`, no `/tmp`, no `/opt`, no other `/data/llm` folder); `scratch/` available and unused (no temp
files needed); commits after each numbered step with named paths, never `git add -A`; no `git stash`, no
`pkill -f` / `pgrep -f`; only the plan's test module run, one at a time; `serve/qfn_engine.py` untouched (the
change is setup-side; no engine file edited); no sub-agents; no questions asked (unattended); no
Co-Authored-By / Claude-Session / Assisted-by lines; no test weakened; no secret written.