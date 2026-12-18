# REVIEW-RESULT.md - review of p3-memory-modes (diff 90e6c05592..HEAD) against PLAN-p3-memory-modes.md / REPORT-p3-memory-modes.md

VERDICT: FIX-FIRST

Rules checked: MEM-9, MEM-11, CTX-7, ERR-12 (ref/SPEC-saguaro.md); plan refs D-008, D-020, D-039 and the plan's UPDATE (D-041, Ken 12-17)

The diff is good engineering and the four delivered steps are solid, but the PLAN's closing UPDATE (D-041)
is not implemented and the brief makes plan conformance binding: a required item missing is FIX-FIRST,
whatever the reason. Detail and evidence below; the manager should decide between reworking the code to
the UPDATE and amending the plan/SPEC first (see F1's timing note).

## Plan conformance

| # | Plan item | Status |
|---|-----------|--------|
| 1 | Platform lock library: `runtime/platform/.../lock.hpp` + `.cpp` - Linux mlock of 2 MiB-aligned arenas then DMA registration via the Ledger backend; ROCm hipHostMalloc within TTM (lock counted only when VmPin shows it); Windows SetProcessWorkingSetSizeEx + VirtualLock (compile-only); macOS wired-limit check (iogpu.wired_limit_mb) with the P10 note on the load line | done (`66ea8542b4`; `runtime/platform/src/lock.cpp:236-360`, `lock.hpp:138-141`) |
| 2 | `memory_mode: dedicated` (settings): at load lock the guarantee's host share + expert RAM tier (HostArena all-at-load), back the device share into the Ledger pool, then CHECK VmLck AND VmPin >= plan (ROCm: VmPin), VRAM backed == plan; failure -> stop with ERR-12 + the fix line | done (`21f9e856ee`; `engines/qfn/src/program/generate.cpp:8287-8410`, `engines/qfn/include/strata/core/memory_modes.hpp:80-92`, `runtime/platform/src/lock.cpp:157-232`) - but see F1: the plan's UPDATE changes this item's failure behaviour |
| 3 | Dedicated: foreign-pressure thread not started; own give-way via `Ledger::retag`, never unpin; shared stays the default | done (`855e681e83`; `generate.cpp:16904`, `18564`, `24485`; `memory_modes.hpp:219-222`) |
| 4 | Tests: lock success, partial lock -> stop with numbers, forced -> shared, ROCm VmPin rule, retag-only give; run ONLY the new tests + mem_ledger_test; REPORT with "Rules checked" + CB2 mangonel steps; don't touch setup's OS prep (P11) | done (`fcce94edbb` tests; `dfc0cf26d2` report; `lock_test.cpp`, `memory_modes_test.cpp`; re-run by this review, all pass - see "Tests" below). Note: the "forced -> shared" test pins the force_config behaviour the UPDATE removes - it will be reworked with F1 |
| 5 | UPDATE (Ken 12-17, D-041): "there is NO force_config. A failed dedicated pin continues on SHARED with a loud load line + /metrics saguaro_pin_failed (p3-force does the reporting); do not add or read force_config here." | **missing** - the diff reads `force_config` (`generate.cpp:8377`), stops on a failed pin instead of continuing shared (`generate.cpp:8378-8384`), and no `saguaro_pin_failed` exists anywhere. See F1 |

## Findings

### F1 (blocking, plan conformance) - the UPDATE (D-041) is not implemented; the diff does the opposite

The plan's closing UPDATE binds: a failed dedicated pin **continues on SHARED** with a loud load line +
`/metrics saguaro_pin_failed`, and `force_config` must not be added or read here. The delivered code:

- reads `o.settings.force_config` and passes it to the verdict - `engines/qfn/src/program/generate.cpp:8376-8377`;
- **stops** the load (ERR-12 `config_invalid`, exit 1) when the pin fails and force_config is absent -
  `engines/qfn/src/program/generate.cpp:8378-8384`, the verdict's stop arm at
  `engines/qfn/include/strata/core/memory_modes.hpp:149-165`;
- continues shared **only** with `force_config: true`, labelled FORCED - `generate.cpp:8385-8397`;
- has no `saguaro_pin_failed` (grep over serve/, engines/, runtime/: no hit).

Timing note for the manager: `PLAN-p3-memory-modes.md` and `REVIEW-BRIEF.md` share the mtime
2026-12-17 16:14:03 -0800, **after** the coder's last commit (16:13:14), the plan file has no git history
(it is in `.git/info/exclude`), D-041 is not yet in `ref/DECISIONS.md`, and `ref/SPEC-saguaro.md`'s MEM-11
and CTX-7 rows still describe exactly the force_config behaviour the diff implements (SPEC MEM-11:
"force_config is the only way past"; CTX-7 likewise). So the UPDATE most likely landed after the coder's
run, and the code conforms to the SPEC as committed but not to the plan as it now stands. Per the brief's
binding rule ("any required item missing or 'deferred' ... is FIX-FIRST, whatever the reason given") the
verdict is FIX-FIRST. The rework itself is small: `dedicated_verdict` loses the force_config parameter and
the stop arm (failed pin -> shared, forced label dropped or kept per the UPDATE's wording), `generate.cpp`
stops reading `o.settings.force_config`, the loud line stays, `saguaro_pin_failed` is either emitted here
or explicitly left to p3-force (the UPDATE's parenthetical reads as p3-force's - confirm with Ken), and
`memory_modes_test.cpp:147-161` + the report's CTX-7 section are reworked to match. Do not merge until
the plan/SPEC and the code agree on one behaviour.

### F2 (medium) - `host_arena()` lost its thread-safe first-use initialisation

`engines/qfn/src/core/layer.cpp:1291-1305` replaces the function-local `static HostArena* arena = []{...}()`
(C++11 magic static: thread-safe initialisation) with a bare `if (g_arena_ptr == nullptr) { ... g_arena_ptr =
new ...; }` check-then-create. On this base the first use is on the main thread at load (the dedicated block's
`ensure_all`, `generate.cpp:8304`, and the pool-adoption paths), so no live race exists today - but the
guarantee was silently dropped, and p3-mem-thread-pregrow ("moves the ensure to the mem thread", per the
comment at `layer.cpp:822-824`) or p3-grow-path moving the first ensure off the main thread would turn it
into a real data race / double creation. Restore the static-local guard (the dedicated flag can still be
read inside it) or add an explicit first-use-on-main-thread assertion.

### F3 (low) - non-thread-safe mutable globals in the lock library

`runtime/platform/src/lock.cpp:248-251` (`aligned_maps()` side map) and `lock.cpp:290-293`
(`windows_locked_total()`) are unsynchronised globals. Fine for the load-time single-threaded use the
library has today; worth a one-line comment (or a note in the header) so a future multi-threaded caller
does not assume otherwise.

### F4 (low) - a misleading fix line when the CUDA arm fails on VmPin with a sufficient rlimit

`runtime/platform/src/lock.cpp:207-214`: when mlock succeeded but registration was refused (VmPin short,
limit over the ask), the line says "the box's RAM or the cgroup's memory cap stopped the lock; check the
free RAM and memory.max" - the actual cause there is the `cudaHostRegister` refusal, not RAM. The numbers
are right; the fix text points at the wrong culprit for that arm.

### F5 (low, informational) - the device-share loop leaves the CUDA device on the last card

`engines/qfn/src/program/generate.cpp:8318-8327`: `cudaSetDevice(dev)` per card with no restore afterwards.
Harmless on this base (the later load paths set the device per use), noted only.

## Checks that passed (evidence)

- **Feature OFF unchanged**: the dedicated step is inside `if (o.settings.memory_mode == "dedicated")`
  (`generate.cpp:8287`; the mode defaults to shared, `memory_modes.hpp:53-55`); the give-way gate adds
  `!dedicated_run` with `dedicated_run = false` unless the dedicated check passed   (`generate.cpp:8233`,
  `18564`, `16904`, `24485`); `host_arena_on()`'s dedicated flag defaults false (`layer.cpp:828-834`);
  `probe_ttm_pinned_limit` is a behaviour-identical extraction of the old inline loop
  (`generate.cpp:3400-3409`). The shared path is unchanged apart from F2's init shape.
- **Generated file**: `serve/qfn_engine.py` and `serve/server.py` are not in the diff. The new INFO lines
  (`generate.cpp:8395`, `8410`) ride the server's existing generic key=value INFO ingestion
  (`serve/server.py:1886-1889`) - no server change needed, as the report claims. (Line refs: the shared INFO
line is `generate.cpp:8395`, the dedicated one `generate.cpp:8410`.)
- **Locks/threads/stdout**: no nested acquire of a non-reentrant lock and no new mutex in the diff;
  `LockArena` has no internal locking (load-time, single-threaded by contract); the new `protocol_printf`
  lines follow the existing line-oriented pattern; dedicated mode starts no new thread (the pressure thread
  is gated off, `generate.cpp:16904`).
- **Tests really exercise the change**: `lock_test` (65 checks) runs the real library against the plan's
  fake seams (fake `/proc/self/status` file, fake rlimit reader, fake `LockOps`/backend), including the
  plan's ERR-12 example "to the digit" and the ROCm VmPin-only rule; `memory_modes_test` (49 checks) runs
  the real planner over the paul fixtures and pins the retag-only rule with a free-counter on the fake
  backend; `mem_ledger_test` (150 checks) is unchanged. No assertion was weakened and no test flipped from
  answering to refusing. The engine's dedicated wiring in `generate.cpp` is not unit-testable on CPU (it
  is GPU-gated) - the report lists it as the manager's work, which is the right split.
- **Tests run by this review** (the plan's three, one at a time, CPU only, `TMPDIR` under `scratch/`,
  `CUDA_VISIBLE_DEVICES=`): `lock_test` Passed (`lock_test: 65 checks OK`), `mem_ledger_test` Passed
  (`mem_ledger_test: 150 checks OK`), `memory_modes_test` Passed (`memory_modes_test: 49 checks OK`).
- **No secrets, no paths outside the repo** in the diff or in this review's run; setup's OS preparation
  untouched (P11); commits are one per numbered step (`66ea8542b4`, `21f9e856ee`, `855e681e83`,
  `fcce94edbb`) plus the report (`dfc0cf26d2`), named-path adds, no Co-Authored-By / Claude-Session /
  Assisted-by trailer lines (the one grep hit is prose inside the report commit's subject).

## GPU tests owed to the manager (none run here - no GPU, no engine build, no nvidia-smi)

As listed in the report and confirmed not run: the engine's CUDA build (the `strata` target with `lock.cpp`
+ the dedicated wiring) and its ctest under a GPU toolkit; the HIP build (the ROCm arm of `engine_lock_ops`,
the VmPin-only check, the TTM refusal path); the Metal build (the wired-limit arm + the P10 note); the
Windows build (the `VirtualLock` arm is compile-only, never compiled on this tree); the real-mlock load on a
box with `LimitMEMLOCK=infinity`; and the CB2 mangonel steps 1-5 of the report - with step 2 ("pin failure
stops") and step 4 ("forced continues shared") needing rework once F1's behaviour decision lands.