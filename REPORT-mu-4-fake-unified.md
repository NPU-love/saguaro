# REPORT-mu-4-fake-unified - 1.4 P3 item 16 (MU-4): gpu::fake unified device

PLAN-mu-4-fake-unified.md (1.4 P3 item 16; DESIGN-metal-unify's MU-4 row, Ken 12-18's Metal decisions; SPEC MEM-7 /
MEM-14 / LIFE-10; DECISIONS-ken-metal-unify Q2/Q3; D-041, D-045). Base: `saguaro/q1-int-14d` (`dc22ce06f7`, the
int-14d review). Branch: `saguaro/q1-mu-4-fake-unified`. Host: this worktree. **CPU only - no GPU, no engine run,
no nvidia-smi, no CUDA/HIP build.** Two code commits (`418e39d95a` step 1, `4298701101` step 2) + this report.

## 1. What the item asked, and what it delivered

**The ask (the plan's one paragraph):** add a unified-memory mode to `gpu::fake` - one pool shared by the device
and the host allocations, capacity from a MetalFacts-style input (total RAM, wired limit, footprint cap) - so the
L1 scenario tests can run "as a Mac" on Linux. The Ledger and the planner see it as unified (no separate host
tier; parking goes to disk per D-045). Tests in ctest: allocation from both sides draws the one pool; the footprint
cap is enforced as a ceiling; over-allocation is reported, never refused (D-041). No Metal code, no `SAGUARO_*`
env knobs.

**What landed:** `gpu::fake` gains `Config::unified` + `Config::unified_facts` and three figures
(`is_unified()`, `unified_capacity()`, `unified_used_bytes()`). In unified mode the device's bytes
(`malloc_device`, VMM chunks) and the host's bytes (`host_alloc`, `host_register`) draw **one** capacity; the
capacity is computed by the planner's own `unified_capacity` rule over the facts, so the fake's ceiling and the
planner's `unified_capacity` are one number from the same facts. There is no separate host tier in this mode (the
per-node caps and the TTM-style pinned limit do not bind), which is what D-045 / SPEC LIFE-10's unified wording
needs: on a give-way's "move to RAM" nothing frees, so the L1 scenario's parking goes to disk. The discrete shape
is byte-unchanged (every unified branch fires only on `cfg.unified`). A new ctest seat
(`gpu_fake_unified_test`) pins the three properties and wires the real Ledger and the real planner over the fake.

No Metal code, no `SAGUARO_*` env knobs: the mode is configured through the library, like every other shape of
the fake.

## 2. Files changed

| Commit | File | Change |
|---|---|---|
| `418e39d95a` (step 1) | `src/gpu/fake/gpu_fake.hpp` | `UnifiedFacts` struct (the planner's `MetalFacts` mirrored field for field: `pool_bytes` / `os_allowance_bytes` / `recommended_max_working_set_bytes` / `wired_limit_bytes`); `Config::unified` + `Config::unified_facts`; `is_unified()` / `unified_capacity()` / `unified_used_bytes()` declared; the host-memory and header comments updated for the unified mode |
| `418e39d95a` (step 1) | `src/gpu/fake/gpu_fake.cpp` | `live_pool_bytes()` (device + VMM + host + the foreign grab, counted once per CTX-3) and `unified_capacity_of()` (the planner's rule: pool - OS allowance, then the lesser of the raised wired limit and the working-set ceiling); `mem_get_info` / `malloc_device` / `vmm_create` / `host_alloc` / `host_register` / `node_free_bytes` draw the one pool in unified mode; `device_integrated` / `cudaDevAttrIntegrated` answer 1; the three figures implemented |
| `418e39d95a` (step 1) | `src/gpu/fake/compat/cuda_runtime.h` | `cudaHostRegisterDefault = 0` (the mem:: backend's flags, mirroring the metal_compat numbering) so `runtime/mem/src/backend_cuda.cpp` compiles against the fake - step 2's Ledger seat |
| `4298701101` (step 2) | `tests/gpu_fake_unified_test.cpp` | new: the unified mode's ctest (271 lines, 79 checks) |
| `4298701101` (step 2) | `CMakeLists.txt` | the `gpu_fake_unified_test` seat under `MAYA_BUILD_TESTS`, next to `gpu_fake_test` (links `maya_gpu_fake`; the shim first on the include path) |

Step 1: 3 files, +129/-14. Step 2: 2 files, +286. No other file touched; `serve/qfn_engine.py` untouched (and not
editable by hand per the brief); no generated file touched.

## 3. What the test pins (the plan's three properties + the two "sees it as unified")

`tests/gpu_fake_unified_test.cpp` uses a 64 MiB-pool "as a Mac" shape (4 MiB OS allowance, 48 MiB working-set
ceiling, 20 MiB raised wired limit -> capacity `min(64-4, 48, 20)` = 20 MiB, the wired limit binding as on the
raised-limit Mac). The formula's terms are checked one at a time (wired binds / working set binds / pool less the
allowance / the whole pool), and the discrete shape's unified figures answer 0.

1. **Allocation from both sides draws the one pool.** The device's 12 MiB, the host's 5 MiB and a 2 MiB registered
   buffer all come off the one capacity (`free_now()` falls 20 -> 8 -> 3 -> 1); a device allocation under the
   host's bytes refuses, and so does a host allocation under the same room; `node_free_bytes(0)` is the pool's
   free (no separate host RAM); a VMM chunk (the arena's shape) and the fake foreign process's grab draw the one
   pool too; freeing on either side gives it back.
2. **The footprint cap is enforced as a ceiling.** The host's side fills the whole 20 MiB cap; a device allocation,
   a host allocation and a chunk each refuse one byte past it; the ceiling is on the pool's total, not per side
   (12 + 8 fills it either way round, and one side giving bytes back lets the other take them).
3. **Over-allocation is reported, never refused (D-041).** The same facts through `saguaro::mem::plan` report the
   over-allocated plan - the shortfall (`101048576 - 20 MiB`), the one `"unified pool"` entry (the planner's
   D-041 shape: one pool, one number), `configured` vs `guaranteed` (1 x 19922, the largest the cap guarantees
   under the request) - and `strata::core::load_verdict` is `kOverAllocated` (it warns and goes on); a fitting
   plan on the same facts is `kValid`, and the fake still serves its in-cap allocation.
4. **The Ledger sees it as unified (no separate host tier).** The real `Ledger` runs over the fake's one pool
   through the real mem:: backend (`runtime/mem/src/backend_cuda.cpp`, the one source of the CUDA/HIP/Metal
   builds, ARCH 14) compiled against the fake's compat shim: `Where::unified` and `Where::host_pinned`
   allocations both draw the one pool (`unified_used_bytes()` counts both kinds once, per CTX-3), the Ledger's
   unified and host views each count their share, and the host kind refuses under the one pool's ceiling.
5. **The planner sees it as unified.** The test converts the fake's `UnifiedFacts` into `MachineFacts`'
   `MetalFacts` field for field (the mirror is the contract it pins), checks `r.unified` and
   `r.unified_capacity == gf::unified_capacity()` - the planner's capacity and the fake's ceiling are one number.

The "parking goes to disk per D-045" half is a design consequence, not a fake-level test: the fake's contribution
is the **absence** of a host tier (host bytes draw the one pool), so a give-way's "move to RAM" frees nothing and
the L1 scenario's parking has nowhere to go but disk. The parking mechanism itself is MU-2's (DESIGN-metal-unify
section 4's L1 cases). The test's comments say so.

## 4. Tests run and their results (CPU only, one at a time)

Environment: `CUDA_VISIBLE_DEVICES=` for every run; logs under `scratch/`. No GPU, no engine, no `nvidia-smi`,
no CUDA/HIP build.

| Test | Command | Result |
|---|---|---|
| `gpu_fake_test` (regression - the fake's own unit test, the discrete shape) | `ctest -R "^gpu_fake_test$"` | **Passed** - 121/121 checks, one for one with the base (the discrete path is byte-unchanged) |
| `gpu_fake_unified_test` (the plan's new seat) | `ctest -R "^gpu_fake_unified_test$"` | **Passed** - 79 checks OK |
| full build (sanity: the shared-header + CMake changes break nothing) | `ninja` (all default targets) | rc 0, 204 steps, zero warnings |
| scratch smoke (not committed) | `scratch/smoke_unified.cpp` | OK (the unified shape's first light) |

The two plan-named test modules were run one at a time, as the brief requires. The full build is a build, not a
test run; it confirms the additive header change and the new CMake seat leave every other target compiling.

## 5. Design decisions and interpretations (disclosed)

1. **"MetalFacts-style input (total RAM, wired limit, footprint cap)" - four fields, the planner's rule.** The
   plan names three figures; `saguaro::mem::MetalFacts` carries four (`pool_bytes`, `os_allowance_bytes`,
   `recommended_max_working_set_bytes`, `wired_limit_bytes`). I mirrored all four and compute the capacity by the
   planner's exact `unified_capacity` rule (planner.hpp's Metal branch: pool - OS allowance, then the lesser of
   the raised wired limit and the working-set ceiling), so the fake's ceiling and the planner's `unified_capacity`
   are one number from the same facts - which is what "the planner sees it as unified" requires. "Footprint cap"
   is read as the resulting `unified_capacity` (MEM-14's "the unified capacity, CTX-3a"). The OS-allowance term
   is kept because the planner subtracts it; dropping it would make the fake's ceiling diverge from the planner's.
   The test pins the equality (`unified_capacity == gf::unified_capacity()`).
2. **Hard ceiling (refuse past the cap), per "enforced as a ceiling".** The plan says the footprint cap is
   *enforced as a ceiling*, so a byte past the capacity refuses (`kErrorMemoryAllocation`) on either side - the
   same refusal semantics the fake's VRAM has always had ("a whole card refuses one more byte", pinned in
   `gpu_fake_test`). Note for MU-2: on a real Mac the Metal allocator does **not** refuse past the footprint cap
   (window.cpp:1894 - "macOS compresses and swaps for it, slower, not stopped"); over-cap growth there is a
   config-level concern (D-041: kept with a warning, never refused), which this item's planner block pins
   (`kOverAllocated`, reported not refused). If MU-2's L1 case 4 ("grows past the cap and logs, with no refusal")
   needs a *physical* allocation past the cap on the fake, the refusal here is the place to revisit - flagged, not
   pre-empted.
3. **D-045 / "parking goes to disk".** The fake's unified mode has no separate host tier (the per-node caps and
   the TTM pinned limit do not bind), which is the precondition D-045 / SPEC LIFE-10's unified wording describes:
   a give-way's "move to RAM" frees nothing on one pool, so the L1 scenario's idle conversations park to disk.
   The parking mechanism is MU-2's; nothing at the fake level tests it.
4. **`cudaDevAttrIntegrated` answers 1 in unified mode** (unified memory is integrated by definition). No
   existing code path turns `Config::unified` on, so no current behaviour changes; the discrete path (and its
   `integrated` flag) is untouched.
5. **The capacity rule mirrors the planner, not `arena_budget.h`.** MU-5 (the sibling branch
   `saguaro/q1-mu-5-mac-facts`, not in this base) moves `arena_budget.h`'s arithmetic to
   `runtime/mem/platform/mac_facts.hpp`. This item's `unified_capacity` mirrors `planner.hpp`'s CTX-3a rule - the
   rule the plan's "MetalFacts capacity" names - not `arena_budget.h`'s `footprint_cap` (the lesser of the working
   set and the RAM less the leave share). If MU-2 / MU-5 later want the fake to carry the arena-budget rule too,
   that is a separate change; the two rules answer different questions (the planner's pool capacity vs the
   arena's fill budget).

## 6. GPU work owed to the manager

**None for MU-4 itself.** This item is the fake: CPU-only, no Metal code, no CUDA/HIP, no engine. Nothing here
touches a card, and the discrete path is byte-unchanged (every unified branch fires only on `cfg.unified`), so no
existing GPU test's behaviour changes and there is nothing to re-run on a card because of MU-4.

For context (downstream, not owed by this item): MU-2's L1 unified scenarios run on Linux CI as CPU tests
(DESIGN-metal-unify sections 4-5); the Mac gate rounds (G3 / G4) and the real Metal unified backend are the
manager's per PLAN-migration P3's exit. Listed so the manager can see MU-4 leaves no GPU debt of its own.

## 7. Open questions for the manager

1. **The three-vs-four input figures** (section 5.1): I mirrored all four `MetalFacts` fields and the planner's
   rule so the fake's ceiling equals the planner's `unified_capacity`. If the plan's "(total RAM, wired limit,
   footprint cap)" meant exactly three input fields (no OS-allowance term), say so and I will narrow
   `UnifiedFacts` - but then the fake's ceiling would no longer equal the planner's, which is the one property the
   item exists for.
2. **Hard vs soft ceiling** (section 5.2): I enforce the cap as a refusal, per "enforced as a ceiling". MU-2's L1
   case 4 may want the fake to allow (and report) a physical allocation past the cap, as the Mac's allocator
   does. Confirm the hard ceiling is what MU-4 wants, or flag the revisit for MU-2.
3. **The capacity rule's home** (section 5.3): `unified_capacity` mirrors `planner.hpp`. Once MU-5 lands
   `mac_facts.hpp`, should the fake's rule be re-expressed over it (one source), or stay as the planner's mirror?
   Left as the planner's mirror for now (this base has no `mac_facts.hpp`).
4. **`UnifiedFacts` -> `MetalFacts` conversion lives in the test.** The fake must not depend on the runtime
   (dependency direction), so the test does the field-for-field conversion and pins the mirror. If P3 wants a
   shared converter, it belongs at the caller (the probe that fills `MachineFacts`), not in the fake.

## 8. Rules checked

- **CPU only**: no GPU, no engine run, no `nvidia-smi`, no CUDA/HIP build. The two plan-named test modules run
  one at a time; the full build is a build, not a test run.
- **Stayed inside the worktree**: relative paths only; every log and the build dir under `scratch/`; no path
  outside the worktree read, listed or written. (The `git check-ignore` that located this report on the shared
  exclude reads git's own index, not a path outside the tree.)
- **Named-path commits, no `git add -A`**: step 1 added the three `src/gpu/fake/` files; step 2 added the test +
  `CMakeLists.txt`; this report is added by named path. No Co-Authored-By / Claude-Session / Assisted-by lines.
- **This report is committed with `git add -f`**: `REPORT-mu-4-fake-unified.md` is on the shared git exclude (the
  house way for the integration/unit reports - the int-14d and ninja-tq-cuh-dup precedents), so a plain `git add`
  would skip it; the named-path `-f` is the disclosed deviation, the manager's `git rm --cached` remedy stands if
  the report should be untracked.
- **No test weakened**: `gpu_fake_test`'s 121 checks pass unchanged; the new test is additive. No Metal code, no
  `SAGUARO_*` env knobs. `serve/qfn_engine.py` untouched.
- **No sub-agents; no questions asked** (run unattended); no `cd` / `cd ..`, no `git stash`, no `pkill -f` /
  `pgrep -f`; scratch files only in `./scratch/`.