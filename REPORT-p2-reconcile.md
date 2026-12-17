# REPORT-p2-reconcile - PLAN-p2-reconcile.md (1.4 P2 item 3: reconcile the Ledger against the platform per OS + the leak detector)

ref/PLAN-migration.md P2 item 3, ref/ARCH-saguaro.md 5.1 (the per-platform table; Windows approximate) and 14, ref/SPEC-saguaro.md MEM-3, OBS-2, OBS-3, ref/DECISIONS.md D-007/D-039.
Four commits (one per step below, plus the polish the review of step 3 caught), all on branch `saguaro/q1-p2-reconcile`. No GPU was used: no CUDA/HIP test binaries, no engine, no nvidia-smi; everything runs on CPU against the fake backend, and the work left for real hardware is listed for the manager at the end.

## 1. What changed

**Step 1 (2c0f7b7a84) - the reconcile core (`runtime/mem/include/saguaro/mem/reconcile.hpp`, header-only like the rest of the pure runtime pieces).**

- `ProcessUse` - what the platform reports for THIS process (MEM-3's source per platform): per-card device figures, the host RSS + pinned (ARCH 5.1's host line - RSS alone is the comparison figure, because VmPin/VmLck count pages RSS already holds and adding them would double-count; the pinned figure rides along for the log line), and the unified platform's one figure (Apple's `task_vm_info.phys_footprint`, once, never RSS + Metal - compared against the WHOLE ledger, since on those platforms every view shares one pool). `approximate` flags the WDDM / HIP-on-Windows source (warn only, MEM-3); `source` names which source filled it.
- `Reconciler::reconcile(const ProcessUse&)` - ARCH 5.1's shape (composition, not a Ledger method: the Ledger keeps the allocation API, the Reconciler reads it). It compares the ledger's per-view **backed + named overheads** (MEM-3: "the ledger total plus named overheads") against the platform's figures - never against the card's free memory, foreign processes are MEM-9's, tracked separately - with D-007's starting bounds: 64 MiB per card, 256 MiB host (the 16 MiB/card tightening lands with P2 item 2's load-time overhead measurement; the caller passes the bound then, and the test exercises it through the constructor). A view without a figure is not checked. A mismatch **above** the bound (strictly; at the bound is not over) is a log line + metrics:
  - `log_line` - one human line (OBS-2), only when over bound: the over-bound views with their top three owner rows (MEM-3's warn shape: "top owners + gap"), the host part (with the pinned figure), the footprint part, the source, and the "approximate (warn only)" label when the source is approximate;
  - `metrics` - the /metrics lines, always filled (OBS-3 lists the reconcile gap): `saguaro_reconcile_gap_bytes{dev=N}`, `saguaro_reconcile_host_gap_bytes`, `saguaro_reconcile_footprint_gap_bytes`, `saguaro_reconcile_over_bound`, `saguaro_reconcile_approximate` - the gate (P2 item 5 / the release gate) reads `ok`/`approximate` and fails on it later; in P2 this is observe-only.
- `LeakDetector` - the plan's "an owner whose bytes only grow across idle periods" (MEM-3: "a steadily rising gap is reported as a leak naming the owners that grew. Leak window 30 min"). One sample per timer tick (the same tick as the reconcile) with the owner's current bytes summed across slots. A run breaks on any decrease (the bytes came back - not a leak) and on any non-idle sample (growth during activity is expected); a run that grew at least once, never decreased and spans the leak window (30 min default) is a `LeakReport` naming the owner, with the run's start/last/grown bytes, duration and sample count. The clock is the caller's monotonic ms, so the CPU test drives it.
- `Ledger::owner_totals()` added (ledger.hpp) - the per-owner current bytes summed across every slot, lock-free reads (ARCH 2.1); the leak detector's input.
- The "on a timer and at load" cadence is the caller's: nothing in the engines calls the Ledger yet (P2 item 4 routes the QFN allocations, item 5 wires the /metrics and the load table), so in P2 nothing calls the Reconciler either - observe-only, as the plan says.

**Step 2 (cb44279f23) - the MEM-3 source per platform (`runtime/mem/include/saguaro/mem/platform_use.hpp` + `runtime/mem/src/platform_use.cpp`).**

- The parsers are **pure functions over the file text** (the host_ram.hpp pattern: the readers take the paths, the parsers take the text), so the CPU test feeds them fixtures - no /proc access, no GPU:
  - `parse_proc_status` - /proc/self/status: VmRSS the figure, VmPin + VmLck the pinned figure; valid only when VmRSS is present;
  - `parse_smaps_rollup` - /proc/self/smaps_rollup: Rss, Private_Dirty. The lenient "Key[: ] value kB" reader takes both the status colon shape and the smaps no-colon shape, and requires a delimiter after the key so "VmPin" never matches a longer name;
  - `read_proc_status` / `read_smaps_rollup` - the thin file readers (defaults: the real paths).
- `read_host_use()` - the per-platform host figure, ARCH 14's platform layer (#ifdef-guarded):
  - Linux: VmRSS (+ VmPin/VmLck as pinned) from /proc/self/status, Private_Dirty from smaps_rollup when present;
  - Windows: the process working set (GetProcessMemoryInfo; the pinned figure is unknown there);
  - Apple: `task_vm_info.phys_footprint` - the one figure (footprint/footprint_valid), never RSS + Metal (MEM-3).
- `ApproxDeviceUse` - the cudaMemGetInfo/hipMemGetInfo delta (MEM-3's source for the platforms with no per-process figure: WDDM, HIP on Windows - approximate, warn only; and the fallback everywhere): `baseline(dev)` at load (after context creation and the named-overhead allocations, before the tracked allocations begin), `figure(dev)` = used - baseline (used = total - free from `Backend::mem_get_info`), clamped at 0 (a foreign process freeing memory can shrink the used figure - MEM-9).
- ARCH 5.1's **exact** Linux sources - NVML per-process on Linux NVIDIA, DRM fdinfo `drm-memory-vram` on Linux AMD - are the gate's hard figures and are NOT implemented here: the plan's enumeration names the sources above for the observe-only reconcile, and the gate that fails on a mismatch lands later (P2 item 5 / the release gate). They will fill the same `ProcessUse` when they land; the header says so.

**Step 3 (c1f8a8d9bf) + polish (e11fa6fce9) - the CPU test (`runtime/mem/tests/reconcile_test.cpp`, registered as `mem_reconcile_test`).**

- 81 checks, all on CPU against a fake backend (the ledger_test pattern; the fake's `mem_get_info` is controllable per card):
  - the parsers over fixture text: the colon and no-colon shapes, missing keys, empty text, the optional pinned figure;
  - the reconcile's math: backed + named overheads vs the figure - exact, +70/-70 MiB over the 64 MiB bound, +60 MiB inside, exactly at the bound (not over), a view without a figure not checked, an invalid figure not checked, the tightened 16 MiB bound through the constructor (D-007's later step);
  - the unified view reconciling like a device view (CTX-3), its log line labelled "unified dev=N";
  - the host: RSS vs the host kinds, the 256 MiB boundary, 1 byte over, the log line carrying the host part and the pinned figure;
  - the Apple footprint vs the whole ledger (550 MiB fixture: device 100 + 300 overheads + host 100 + 50), over the bound;
  - the metrics lines (the exact gap metric string, the host gap, the over_bound flag) and the "approximate (warn only)" label;
  - the leak detector: the 30 min default window, a growing idle run naming the owner (with the run's bytes/duration), flat runs not a leak, a decrease breaking the run (the new run starts at the decrease), busy samples resetting the run (growth during activity is expected; a busy sample mid-run breaks it), only the growing owner named, `reset()`;
  - `owner_totals` summing across devices and host kinds;
  - `ApproxDeviceUse`: the baseline, the figure growing with used, the clamp at 0 when a foreign free shrinks the used figure, a card with no figure refusing everything.
- ASan caught the test's own unfreed blocks (the weights/host blocks stay live across the footprint/metrics blocks by design); fixed by declaring them at main scope and freeing them at the end (the check `fake.live_count() == 0` now proves it).
- The polish (e11fa6fce9): the host log line now carries the pinned figure, which the header says rides along for the log line but did not reach it; the test check covers it.

## 2. Files

| File | State |
|---|---|
| `runtime/mem/include/saguaro/mem/reconcile.hpp` | new (step 1), polish in e11fa6fce9 |
| `runtime/mem/include/saguaro/mem/ledger.hpp` | + `owner_totals()` + `<array>` (step 1) |
| `runtime/mem/include/saguaro/mem/platform_use.hpp` | new (step 2) |
| `runtime/mem/src/platform_use.cpp` | new (step 2) |
| `runtime/mem/tests/reconcile_test.cpp` | new (step 3), polish in e11fa6fce9 |
| `CMakeLists.txt` | `mem_reconcile_test` registered next to `mem_ledger_test` (step 3) |

Nothing outside `runtime/mem` + the CMake registration references the new code: the feature is observe-only, `serve/` untouched, no engine calls it (P2 item 4 routes, item 5 wires).

## 3. Tests run and their results (all CPU-only)

| Test | Result |
|---|---|
| `mem_reconcile_test` via g++ -std=c++20 -Wall -Wextra -O1 (fake backend) | 81 checks OK |
| same under -fsanitize=address,undefined | 81 checks OK |
| same under -fsanitize=thread | 81 checks OK |
| `mem_ledger_test` re-run after the ledger.hpp addition (g++, plain) | 119 checks OK (unchanged from the ledger-lib step) |
| same under -fsanitize=address,undefined | 119 checks OK |
| same under -fsanitize=thread | 119 checks OK |
| cmake configure (MAYA_BUILD_TESTS=ON, Ninja) + build of both targets + `ctest -R "^(mem_reconcile_test\|mem_ledger_test)$"` | configured clean, built clean, 2/2 passed |
| `g++ -fsyntax-only -std=c++20 -Wall -Wextra` of reconcile.hpp (with a TU exercising it) and platform_use.cpp | clean |
| scratch probe of the parsers (status fixture: rss 1 GiB, pinned 96 MiB; rollup fixture: private_dirty 256 MiB; missing key: invalid) | as expected |
| `python tools/check_hip_compat.py` | passes (no new CUDA names; the files touch none) |

No other test module was run (the plan names the CPU tests with the fake backend: `mem_reconcile_test`, plus `mem_ledger_test` as the regression for the touched ledger.hpp). No GPU binary was built or run; no engine; no nvidia-smi.

## 4. Rules checked (the MEM/ARCH/OBS rules this step touches)

- **MEM-3** (the reconciliation): the ledger total plus named overheads is compared against THIS process's own use, never the card's free memory (foreign processes are MEM-9's, tracked separately - the approximate figure clamps a foreign free at 0 rather than reporting it); the starting bounds 64 MiB/card and 256 MiB host, strictly "above" (D-007); the 16 MiB/card tightening is the caller's bound, ready for P2 item 2; production warns with the top owners + the gap (the log line); a steadily rising gap is reported as a leak naming the owners that grew (the LeakDetector); the leak window is 30 min (MEM-3, D-039/S-3); the per-platform sources: /proc/self/status + smaps_rollup on Linux, task_vm_info.phys_footprint on the Mac (unified, never RSS + Metal), the cudaMemGetInfo/hipMemGetInfo delta labelled approximate on WDDM / HIP-on-Windows with the warn-only semantics carried in the result. The exact Linux sources (NVML, DRM fdinfo) are the gate's hard figures and land with the gate wiring (open question 1).
- **D-007**: the tolerance split (tests and the gate fail, production warns) is carried by the result's `ok`/`over_bound` flags + the `approximate` label; the caller decides the severity. The bounds are the constructor's defaults, so the tightening needs no code change here.
- **D-039**: the signed round-4 decisions this implements (MEM-3's per-platform sources, the 30 min leak window).
- **OBS-2**: the log line is one human line (the test checks no '\n' in it); the event schema file (obs/events.toml) does not exist in this branch yet - when it lands, the reconcile event name + fields register there (open question 5).
- **OBS-3**: the reconcile gap is a /metrics figure - the metrics lines are always filled (healthy included), with the per-card, host and footprint gaps + the over_bound/approximate flags.
- **ARCH 5.1** (the Ledger's API shape + the per-platform source table): `reconcile(const ProcessUse&)` in that shape (composition over a Ledger method - the Ledger keeps the allocation API); the table's Windows row is the approximate source (warn only, labelled); the host line's "RSS + pinned" is carried (RSS the figure, pinned the companion - see open question 3); the Apple row's "once (unified), never added to the Apple figure" is the footprint check against the whole ledger.
- **ARCH 14** (the platform layer): the Windows (GetProcessMemoryInfo) and Apple (task_info) paths are #ifdef-guarded; the Linux paths are the real ones.
- **ARCH 17.1** (the Mac through 1.4: "MEM-3 reconcile: yes, phys_footprint, hard"): the task_info path is implemented and guarded; the hard gate itself is the later wiring.
- **ARCH 2.1** (lock-free reads): `owner_totals()` reads the atomics lock-free; the reconcile runs at a quiet point on the caller's thread and the table() snapshot takes the ledger's mutex.
- **CTX-3** (unified memory is one pool counted once): the unified view reconciles like a device view; on a unified platform the one footprint figure covers the whole ledger.
- **MEM-2**: the reconcile reads the table's views (backed, overheads, per-owner rows) - the MEM-2 table is the reconcile's input, as the ledger-lib report said it would be.
- **MEM-1**: no raw allocation calls added - platform_use.cpp touches no cudaX/hipX names (check_hip_compat.py passes); the device figures come through the `Backend` interface's `mem_get_info`.

## 5. GPU work left for the manager (none run here)

1. **The Mac build of the guarded path**: `read_host_use()`'s `task_info(TASK_VM_INFO)` branch compiles only on macOS - the Mac Metal build (which gains `platform_use.cpp` when runtime/mem joins the engine build, P2 item 4) is the first real compile; expect clean (the API is the documented `task_vm_info_data_t.phys_footprint`).
2. **The Windows build of the guarded path**: the `GetProcessMemoryInfo` branch needs psapi on the link line (the header comment says so); CI's Windows target is the first real compile.
3. **A real-hardware reconcile run** (Linux NVIDIA/AMD, the Mac): once P2 item 4 routes the QFN allocations through the Ledger and item 5 wires the load/timer calls, the figures become meaningful; until then the sources are exercised only by the CPU test. The exact NVML (Linux NVIDIA) and DRM fdinfo (Linux AMD) sources land with that wiring (open question 1) and will need a card to verify against.
4. Nothing in the engines calls the reconcile yet, so no behaviour change can reach a card from this step.

## 6. Open questions

1. **The exact Linux sources (NVML per-process, DRM fdinfo `drm-memory-vram`)** are ARCH 5.1's hard-gate figures but not in the plan's enumeration for this observe-only step; they land with the gate wiring (P2 item 5 / the release gate) and fill the same `ProcessUse` (the seam is ready: a `DeviceFigure` per card, `approximate=false`). The DRM fdinfo line format should be verified on mangonel/mortar when it lands.
2. **The baseline convention for `ApproxDeviceUse`** (baseline after context creation and the named-overhead allocations, before the tracked allocations begin, so the figure covers what the ledger tracks after the baseline) is documented in the header but is a P2 item 4/5 load-sequence decision; the 16 MiB/card tightening (item 2) interacts with it.
3. **"RSS + pinned" (ARCH 5.1's host line)**: the reconciler compares RSS alone and carries VmPin/VmLck as the companion figure, because the pinned pages are resident and RSS already counts them - adding them would double-count. If the gate calibration wants the literal sum (or Private_Dirty instead of RSS - smaps_rollup's figure rides along in `HostUse`), it is a one-line change at the wiring.
4. **The footprint bound** takes the host bound (256 MiB): the Apple figure is a whole-process figure, not a card figure; an Apple-specific bound (the recommended working set / the wired limit, ARCH 5.2's unified line) is a later calibration.
5. **obs/events.toml** (OBS-2's event schema) does not exist in this branch; when it lands, the reconcile event's name + fields (the gap, the bound, the source, the approximate flag, the leak reports) register there, and the log line's shape may follow the schema.
6. **The leak detector watches owners, not the gap itself**: MEM-3's "a steadily rising gap" is covered by naming the owners that grew (the plan's wording: "an owner whose bytes only grow across idle periods"); a gap-trend detector on top (the platform figure minus the ledger, sampled) would need the platform source on every tick - the reconcile result carries the gap numbers for a caller that wants it.
7. **`platform_use.cpp` has no build target yet** outside the test (same seam as the ledger-lib's open question 2: the `saguaro_rt_<backend>` libraries of ARCH 14's one CMake project land with P2 item 4); the Mac/Windows builds pick it up then.