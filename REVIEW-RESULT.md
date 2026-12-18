# REVIEW-RESULT - mu-4-fake-unified (1.4 P3 item 16: gpu::fake unified device)

MERGE-WITH-NITS

Read-only review of `git diff dc22ce06f7880da28aa3752859bd76b80ba3e1f0..HEAD` (three linear commits -
`418e39d95a` step 1, `4298701101` step 2, `5c6d2a3bf8` the report; 6 files, +585/-14) against
PLAN-mu-4-fake-unified.md and REPORT-mu-4-fake-unified.md. Load-bearing claims re-verified in this
worktree, not taken on the report's word: the per-commit file stats, the capacity-rule equality against
planner.hpp term for term, the Ledger/backend path the test claims to run, every guard on the discrete
path, the report's exclude/-f disclosure, the window.cpp citation, and a CPU-only re-run of both test
modules (logs under scratch/). No GPU, no engine, no nvidia-smi, no CUDA/HIP build; the GPU list is
"none owed" with the reason (below).

## What the diff is

`gpu::fake` gains a unified-memory mode: `Config::unified` + `Config::unified_facts` (a `UnifiedFacts`
mirroring the planner's `MetalFacts` field for field) and three figures (`is_unified()`,
`unified_capacity()`, `unified_used_bytes()`). In the mode the device's bytes (`malloc_device`, VMM
chunks) and the host's bytes (`host_alloc`, `host_register`) draw ONE capacity computed by the planner's
own `unified_capacity` rule, so the fake's ceiling and the planner's `unified_capacity` are one number
from the same facts; there is no separate host tier (the per-node caps and the TTM pinned limit do not
bind - D-045 / SPEC LIFE-10's unified wording). The compat shim gains `cudaHostRegisterDefault` so the
real mem:: backend (`runtime/mem/src/backend_cuda.cpp`) compiles against the fake, and a new ctest seat
(`gpu_fake_unified_test`) pins the plan's three properties plus the real Ledger over the fake's one pool
and the real planner over the same facts. The discrete path is guarded branch by branch (verified).

## Findings by severity

**Blocking: none.** Every plan requirement is done (table below); no test weakened (the diff changes no
existing test; `gpu_fake_test` passes 121/121 unchanged); no required item skipped.

**Nits (non-blocking):**

- **N1 - the third "integrated" answer was not updated with the other two.** `device_integrated` and
  `device_get_attribute(kAttrIntegrated)` answer 1 in unified mode
  (src/gpu/fake/gpu_fake.cpp:248, :256), but the shim's `cudaGetDeviceProperties` still answers
  `cfg.integrated ? 1 : 0` (src/gpu/fake/compat/cuda_runtime.h:235) - 0 in a unified config that does
  not also set `integrated`. The engine's host files read the property's field
  (engines/qfn/src/program/generate.cpp:4274, :9358, :9434, :9484). No impact today: nothing in the
  tree sets `Config::unified` (scan: only the new test does) and no fake test links the engine's TUs,
  so no behaviour changes with the feature off or on. Flagged for MU-2: if its L1 scenarios read the
  property through the engine's host code on the fake, the two answers diverge; the one-line fix
  (`cfg.unified || cfg.integrated`) is the manager's call. The report disclosed the attribute answer
  (report §5.4) but not this one.

**Manager confirmations (raised by the report itself; I verified the substance, they are not coder
errors):**

- **M1 - hard vs soft ceiling.** The fake refuses one byte past the capacity
  (src/gpu/fake/gpu_fake.cpp:311-316, :418-426, :471-479, :686-692), per the plan's "enforced as a
  ceiling" and the fake's long-standing VRAM semantics. On a real Mac the allocator does NOT refuse past
  the footprint cap - the report's citation checks out (engines/qfn/metal/src/engine/window.cpp:1894:
  "past the engine's own footprint cap the K/V grows anyway - macOS compresses and swaps for it, slower,
  not stopped"). Report §5.2 / open question 2: confirm the hard ceiling, or revisit for MU-2's L1 case
  4 ("grows past the cap and logs, with no refusal").
- **M2 - three vs four input figures.** The plan names "(total RAM, wired limit, footprint cap)";
  `UnifiedFacts` mirrors all four `MetalFacts` fields and keeps the planner's OS-allowance term, so the
  fake's ceiling equals the planner's `unified_capacity` exactly (pinned at
  tests/gpu_fake_unified_test.cpp:243-244). I re-derived the rule equality myself:
  `unified_capacity_of` (src/gpu/fake/gpu_fake.cpp:118-125) is term-for-term
  runtime/mem/include/saguaro/mem/planner.hpp:274-277 (its saturating subtraction == the fake's
  `pool > allowance ? pool - allowance : 0`; same min order). Report §5.1 / open question 1 stands: if
  Ken meant exactly three input fields, narrowing breaks the one property the item exists for.
- **M3 - the capacity rule's home.** The fake mirrors `planner.hpp`, not `arena_budget.h`, until MU-5
  lands `runtime/mem/platform/mac_facts.hpp` (report §5.3 / open question 3). Correct for this base
  (no `mac_facts.hpp` here); the mirror is pinned field-for-field by the test's conversion
  (tests/gpu_fake_unified_test.cpp:225-233).

## Verification I ran (CPU only, one at a time)

Environment: `CUDA_VISIBLE_DEVICES=` and `TMPDIR=scratch` for every run; logs under `scratch/`
(`review_unified_test.log`, `review_discrete_test.log`). No GPU, no engine, no nvidia-smi, no
CUDA/HIP build.

| Check | Command | Result |
|---|---|---|
| the plan's new seat | `ctest --test-dir scratch/build -R "^gpu_fake_unified_test$"` + the binary direct | **Passed** - 79 checks OK, one for one with the report's claim |
| the discrete regression | `ctest --test-dir scratch/build -R "^gpu_fake_test$"` + the binary direct | **Passed** - 121/121, one for one with the base (feature-OFF unchanged, empirically) |
| build state at HEAD | `ninja -n` in scratch/build | "no work to do" - the configured tree matches HEAD exactly; `scratch/build_all.log` (the coder's) shows 204 steps, 0 warning lines |

Static verification, all re-done by me on the diff:

- **Feature OFF unchanged.** Every unified branch fires only on `cfg.unified`: gpu_fake.cpp:267
  (`mem_get_info`), :311-312 (`malloc_device`), :418 (`host_alloc`), :471 (`host_register`), :522
  (`node_free_bytes`), :687-688 (`vmm_create`), and the two integrated answers (:248, :256) collapse to
  `cfg.integrated` when off. `live_pool_bytes` / `unified_capacity_of` (gpu_fake.cpp:106-125) are new
  functions reachable only from those branches and the three new figures. The discrete expressions are
  the original ones verbatim (`cap - min(live, cap)` with `cap = vram_bytes`, `live =
  live_device_bytes(dev)`). `gpu_fake_test`'s 121 checks pass unchanged; `tests/gpu_fake_test.cpp` is
  not in the diff.
- **Nothing turns the mode on.** Scan: no code outside `src/gpu/fake` and the new test sets
  `Config::unified` / `unified_facts`; the default is `false` (src/gpu/fake/gpu_fake.hpp:88).
- **Locks / threads / stdout.** One non-reentrant `std::mutex` guards every table
  (src/gpu/fake/gpu_fake.cpp:69-72); the new helpers are lock-free and run under it (their comments say
  so); the three new figures each acquire once. The Ledger's own `mu_` nests into the fake's from
  `alloc_raw` (runtime/mem/include/saguaro/mem/ledger.hpp:475-483) - one order only, the fake never
  calls the Ledger. No new threads, no new prints (the test's single final printf is single-threaded).
- **The Ledger seat is real.** `Where::unified` -> `alloc_device` -> `cudaMalloc` -> the fake's
  `malloc_device`; `Where::host_pinned` -> `alloc_host(pinned)` -> `cudaHostAlloc` -> the fake's
  `host_alloc` (ledger.hpp:478-480 through the shim's forwards at src/gpu/fake/compat/cuda_runtime.h:113,
  :129). The test compiles the real `runtime/mem/src/backend_cuda.cpp` (the one source of the CUDA/HIP/
  Metal builds) against the shim; its one new symbol need, `cudaHostRegisterDefault`
  (backend_cuda.cpp:76), is the shim's added constant (compat/cuda_runtime.h:82) - value 0, matching
  CUDA and the metal_compat numbering. The Ledger reserves without a capacity check (accounting only),
  so the test's refusal check exercises the fake's ceiling through the real backend path - genuine.
- **The planner seat is real.** `MachineFacts::metal` is `std::optional<MetalFacts>`
  (planner.hpp:92); the test's field-for-field conversion pins the mirror; the Metal branch
  (planner.hpp:271-297) is what runs; `"unified pool"` is the planner's own entry name
  (planner.hpp:149, :486); `load_verdict`'s `kOverAllocated` path is
  engines/qfn/include/strata/core/load_plan.hpp:49-52. The test's arithmetic re-derived by me:
  need = 1 MiB + 100000 x 1000 B = 101048576 vs the 20 MiB cap; guaranteed.context =
  (20971520 - 1048576) / 1000 = 19922 - both match the pins.
- **Generated files / serve.** `serve/qfn_engine.py` and every generated file untouched (the diff is
  the six named files); no generator route implicated. No conflict markers. No secrets and no
  out-of-repo paths in the diff (scan clean - the only "token" hit is the test's
  `kv_bytes_per_token`).
- **No Metal code; no env knobs.** No Metal file in the diff; the diff's five `SAGUARO_` mentions are
  comments ("no SAGUARO_* env knobs"), no `getenv` anywhere in the fake.
- **Commit hygiene.** Per-commit stats match the report (step 1: 3 files +129/-14; step 2: 2 files
  +286); author Ken, empty trailers (no Co-Authored-By / Claude-Session / Assisted-by lines); the
  branch carries no upstream (no push); the base is exactly `dc22ce06f7` (the int-14d review), an
  ancestor of HEAD, linear.
- **The report's own disclosure verified.** `REPORT-mu-4-fake-unified.md` sits on the shared git
  exclude (confirmed with `git check-ignore --no-index`; exclude line 1873), so the named-path `-f`
  was indeed needed - the disclosed deviation is accurate, and the manager's `git rm --cached` remedy
  stands if the report should be untracked.

## Plan conformance

The PLAN is one paragraph with no numbers; every requirement it carries is listed. None is missing or
deferred by the coder, so the conformance rule (a skipped item is FIX-FIRST) is not engaged; no test
changed from "answered" to "refused/fails" and no assertion weakened (`tests/gpu_fake_test.cpp` is not
in the diff and passes 121/121; the new test is additive).

| # | Plan requirement | Status | Where |
|---|-----------|--------|-------|
| 1 | gpu::fake gains a unified-memory mode: one pool shared by the device and host allocations | done - `418e39d95a` | `live_pool_bytes` (src/gpu/fake/gpu_fake.cpp:106-113: device + VMM + host + the foreign grab, counted once per CTX-3); `malloc_device` / `vmm_create` / `host_alloc` / `host_register` draw it (gpu_fake.cpp:311-316, :686-692, :418-426, :471-479) |
| 2 | Capacity from a MetalFacts-style input (total RAM, wired limit, footprint cap) | done - `418e39d95a` | `UnifiedFacts` (src/gpu/fake/gpu_fake.hpp:65-70) mirrors the planner's `MetalFacts` field for field; `unified_capacity_of` (gpu_fake.cpp:118-125) equals the planner's rule (planner.hpp:274-277) term for term; the four-figures reading of the plan's three is disclosed (report §5.1, confirmation M2 above) |
| 3 | So L1 scenario tests can run "as a Mac" on Linux; the Ledger and the planner see it as unified (no separate host tier; parking goes to disk per D-045) | done - `418e39d95a` + `4298701101` | host bytes draw the one pool and the per-node caps / TTM pinned limit do not bind (gpu_fake.cpp:418-426, :471-479); the real Ledger over the real backend seat (tests/gpu_fake_unified_test.cpp:180-218) and the real planner seat (:220-267); the parking mechanism itself is MU-2's (DESIGN-metal-unify §4) - the fake's contribution is the absent host tier, disclosed (report §5.3) |
| 4 | Tests in ctest: allocation from both sides draws the one pool | done - `4298701101` | tests/gpu_fake_unified_test.cpp:115-153 (device 12 + host 5 + registered 2 + a VMM chunk + the foreign grab all off the one 20 MiB capacity; refusal under the host's bytes on the device side and vice versa; freeing on either side gives back; the seat registered in CMakeLists.txt:2420-2433) |
| 5 | Tests in ctest: the footprint cap is enforced as a ceiling | done - `4298701101` | tests/gpu_fake_unified_test.cpp:155-178 (the host fills the whole cap; a device alloc, a host alloc and a chunk each refuse one byte past it; the ceiling is on the pool's total, not per side); the hard-ceiling reading is disclosed (report §5.2, confirmation M1 above) |
| 6 | Tests in ctest: over-allocation is reported, never refused (D-041) | done - `4298701101` | tests/gpu_fake_unified_test.cpp:220-267 (the same facts through `saguaro::mem::plan`: the shortfall, the one "unified pool" entry, configured vs guaranteed 1 x 19922; `load_verdict` is `kOverAllocated` - warns and goes on; a fitting plan on the same facts is valid and the fake still serves) |
| 7 | No Metal code | done | the diff touches no Metal file - six files only: the fake's two, the compat shim, the new test, CMakeLists.txt, the report |
| 8 | No SAGUARO_* env knobs | done | the mode is configured through the library (`Config::unified`); the diff's five `SAGUARO_` mentions are comments; no `getenv` in the fake (scan) |
| 9 | REPORT-mu-4-fake-unified.md | done - `5c6d2a3bf8` | committed with the named-path `-f`: the file sits on the shared git exclude (verified, exclude line 1873) - the disclosed deviation, the int-14d / ninja-tq-cuh-dup precedent; the manager's `git rm --cached` remedy stands |
| 10 | Named paths, plain commit messages, no attribution lines, no push | done | three single-purpose commits, named-path adds (no `git add -A`), empty trailers, the branch carries no upstream |
| 11 | Base: int-14d (`dc22ce06f7`) | done | the review diff's base is exactly `dc22ce06f7`; three linear commits on top, no merges, base is an ancestor of HEAD |

## GPU work owed to the manager

**None from MU-4.** The item is the fake: CPU-only, no Metal code, no CUDA/HIP, no engine; the discrete
path is byte-unchanged (every unified branch fires only on `cfg.unified`, verified above and pinned
empirically by `gpu_fake_test` 121/121), and nothing in the tree turns the mode on, so no existing GPU
test's behaviour changes and there is nothing to re-run on a card because of MU-4. Downstream context,
not owed by this item: MU-2's L1 unified scenarios run on Linux CI as CPU tests; the Mac gate rounds
(G3 / G4) and the real Metal unified backend are the manager's per PLAN-migration P3's exit. The report
lists the same (report §6); I concur.

## Rules checked

Rules checked: MEM-7, MEM-14, LIFE-10 (ref/SPEC-saguaro.md - the unified wording this fake mode
implements: MEM-7/LIFE-10's "moving to RAM frees nothing ... park to disk" precondition, MEM-14's
"the unified capacity, CTX-3a"; D-041 over-allocation reported-never-refused and D-045 unified parking
are the decisions the plan binds and the tests pin). No SPEC file is in the diff. The brief's
plans/arch-next/SPEC-saguaro.md path is absent from this worktree (no plans/ dir) - the house reading
from the int-14d and int-p5b reviews applies; tools/review_lint.py run on this file: OK.

## Process notes

- Wrote REVIEW-RESULT.md only; no code edited; the two test runs and this review's scratch logs are the
  only writes besides the file (scratch/review_unified_test.log, scratch/review_discrete_test.log).
- No GPU, no engine, no nvidia-smi; no path outside the worktree read, listed or written; relative
  paths only; no cd / cd .., no git stash, no pkill -f / pgrep -f; no sub-agents; no questions asked
  (unattended); the two plan-named test modules run one at a time; the report committed by its author
  before this review - nothing of the coder's to re-commit.