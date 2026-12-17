# REVIEW-RESULT - p3-plan-at-load

VERDICT: FIX-FIRST

Reviewed `git diff bcd95ddcbc54fccfb97f88c226f8a827bbb9d2b7..HEAD` (4 commits: f96bec7a28 step 1, f2b468c914
steps 2-3, 3740e7bba6 step 4, 7dbd0a7c84 the report) against PLAN-p3-plan-at-load.md (incl. the manager's
binding override note and ref/DECISIONS-ken-p3.md's CHANGE) and REPORT-p3-plan-at-load.md. 10 files, +1185/-3.
Working tree clean; nothing edited by this review except this file.

## Findings by severity

### BLOCKING - F1: the physical gate under-prices the must-stay weights for native packs, so the branch's one
refusal is near-dead on the production pack form (correctness bug; plan item 2's refusal misfires)

- The gate (generate.cpp:5443-5471) plans over `pool_bytes` - the arena's compacted bytes with the load's skip
  set (generate.cpp:5436-5440) - and never adds the natively served dense matrices:
  `plan_demand(g, o, pool_bytes, expert_layout().total)` at generate.cpp:5463. On a native pack the skip set
  empties the arena of the natively served matrices (the report's own open question 1, REPORT:221-227:
  "Production packs are native (the skip set empties the arena of the natively served matrices)"), and those
  bytes are uploaded to the card by `NativeDense::load` after the gate (generate.cpp:5533-5541). They are real
  must-stay VRAM - the report's own guarantee point counts them (`wt.report().arena_bytes +
  native_dense.allocated_bytes()`, generate.cpp:8124-8127) - and the exact pre-load figure already exists:
  `NativeDense::served_weight_bytes` (native_dense.hpp:45, native_dense.cpp:253), which --plan uses for this
  very purpose (generate.cpp:4184: `plan_demand(g, o, pool + native_must, experts)`). The gate does not.
- Consequence: the planner charges `dl.must = weights_must split (+ vision loan on card 0)`
  (planner.hpp:313), and `load_verdict` refuses only when `dl.must > dl.capacity` (load_plan.hpp:72-76). With
  must ≈ the arena only, on a native (production) pack the physical test almost never fires: a config whose
  full must-stay weights (arena + native dense + loan) do not fit a card's capacity after the overheads and
  the caps passes the gate, the arena is allocated, and the load then either runs (the caps are planner-only -
  MEM-10 - and cudaMalloc does not enforce them) or dies on a generic cudaMalloc error (generate.cpp:5535-5537,
  the arena failure path at 5472+) instead of the one ERR-12 numbers line. The guarantee point - the only place
  with the correct loaded figures - never refuses (no return in the block, generate.cpp:8128-8146), so the
  wrong figure is the one that decides refusal.
- This breaks the report's own rule text ("the weights that must stay past a card's capacity after the named
  overheads and the user's caps ... stops, with the one config_invalid line, before the weights load",
  REPORT:19-21; ref/DECISIONS-ken-p3.md: "weights + the minimum working set do not fit") and the promise to the
  manager (REPORT:200-203, card step 3: "a config whose weights that must stay do not fit a card after the
  overheads and the caps (e.g. vram_cap_mib under the weights) -> the one ERR config_invalid: ... line (stderr
  and the protocol), exit 1, before the weights load (the arena is never allocated)"). On a native pack with a
  cap under the full weights but above the arena's bytes, the arena IS allocated and the line never prints -
  card step 3 as written does not fire.
- The tests do not catch it: PlanAtLoadPins pins the gate's position, its one verdict and its lines, but not
  the demand's figure (serve/test_paul_kv_180k.py:339-357); load_plan_test's infeasible cases pass
  `weights_must_bytes` directly into `plan()` (load_plan_test.cpp:130, 141-147), bypassing the gate's caller.
- Fix sketch: at the gate, add the served set the way --plan does - when `!o.native_preset.empty()`,
  `served_weight_bytes(o.native_shards, o.native_ple_key, native_must, err)` (use the load's `native_ple_key`,
  not the --plan block's hard-coded `true`, generate.cpp:4155/4163) and pass `pool_bytes + native_must`;
  extend the gate pin to check the demand carries the served bytes. Note for the manager: the caps sub-case
  also rests on a reading - the report's rule counts the user's caps in the physical test (MEM-10: caps
  "lower capacity for the planner"), while ref/DECISIONS-ken-p3.md's CHANGE says refusal stays only where the
  model "physically cannot run" (a cap-only shortfall arguably should warn+flag, not refuse). Either way the
  arena-only figure is wrong; the caps semantics is the manager's to confirm.

### MEDIUM - F2: plan item 1's "P2's measured named overheads (load_overheads.hpp)" shipped as constants -
documented stopgap, flagged for the manager to rule on

The demand charges `kActivationOverheadBytes + --vram-reserve-mib` (load_plan.hpp:86-93), not a measured
figure: `named_overhead_device_bytes(700) == 2237241754`, the production fixtures' constant exactly
(pinned, load_plan_test.cpp:92). `load_overheads.hpp`'s `OverheadMeter` (runtime/mem/include/saguaro/mem/
load_overheads.hpp:81) needs a `Ledger` + `Backend` the engine does not have - nothing in the tree calls the
meter, its wiring is P2 item 4, not started (ref/P3-BREAKDOWN.md Q2) - so no measured figure exists anywhere
to charge, and wiring the meter here would be another branch's job. The report is transparent about the
stopgap (REPORT:52-56) and lists verification against measured loads as manager work item 7 (REPORT:213-215).
Marked done-with-stopgap in the conformance table below; under the brief's strict "deferred by the coder is
FIX-FIRST whatever the reason given" rule the manager may rule it a second blocking item - the verdict is
FIX-FIRST either way (F1).

### LOW - F3: --plan's demand is an estimate that can drift from the load's (advisory CLI; minor)

- generate.cpp:4155/4163 hard-code `include_ple_key = true`; the load uses `o.native_ple_key`
  (generate.cpp:5322). --plan also ignores `--keep-canonical` (the load honours it, generate.cpp:5319-5320),
  inserts `output.weight`/`token_embd.weight` unconditionally while the load does so conditionally
  (generate.cpp:5326/5334), and skips the load's hc/ple skip handling (generate.cpp:5327-5339) - so --plan's
  `pool_bytes` can differ from the load's. The gate and the load share the load's real figures, so only the
  CLI's printed numbers drift.
- generate.cpp:4077-4086: the config-args loop steps by 1 over overlapping pairs (`i + 1 < args->a.size()`),
  so a value that happens to equal a flag name would be misread as a pair; and `o.max_context == 4096`
  (generate.cpp:4086) cannot tell an explicit `--max-context 4096` from the struct default (the comment names
  the assumption). Cosmetic.

### LOW - F4: two independent log voices at load - the rc5 WARNING and the plan WARNING can contradict

The rc5 gd block (generate.cpp:8095-8106, unchanged per the override) and the new plan block
(generate.cpp:8128-8146) each compute "does the guarantee fit" with different formulas. On one box a load can
print the rc5 "guaranteed at load" line and the plan's `WARNING: the guarantee of ... does not fit` line
together (or the reverse). Harmless and additive - the override keeps the rc5 pin, and the INFO flag correctly
rides the plan's verdict only (generate.cpp:8139/8143) - but the two voices should be reconciled in a
follow-up so the log says one thing.

## Verified clean (the brief's checklist)

- **Correctness beyond F1**: the probes match their claims - per-card TOTAL VRAM from `cudaMemGetInfo`'s total
  with the current device restored (generate.cpp:3340-3358), MemTotal + the cgroup limit (3367-3375), the card's
  NUMA node (3352, `device_numa_node`, numa_place.cpp in both build lists), the TTM `pages_limit` with the ttm
  then amdgpu path and the page-size scale (3385-3392), the Metal figures incl. `arena_keep` from the engine's
  own header (3398-3417; the include path exists, engines/qfn/metal/CMakeLists.txt:154-157, and
  `arena_keep` is at engines/qfn/metal/src/engine/arena_budget.h:80). `expert_layout_load` runs before the gate
  (generate.cpp:4957), `g` and `primary_device`/`split_devs`/`stages` are in scope at both moments, all APIs
  checked against the headers (planner.hpp, weights.hpp:120, native_dense.hpp:29/45, expert_layout.hpp:96,
  settings_file.hpp:39-41, sf_json.h:49). Fail-open by design where facts are unreadable (no device lines ->
  over-allocated, never refused; load_plan.hpp:67-76, pinned at load_plan_test.cpp:164-170).
- **Behaviour with the feature OFF / unchanged paths**: the rc5 block is byte-identical (the diff does not
  touch it); the new engine output is additive (plan table + guaranteed/WARNING lines on stderr, one
  `INFO over_allocated=` protocol line in serve only); `/health`'s key is absent until the engine says it
  (the `is not None` check at serve/server.py:10739 correctly keeps a 0), older engines and MockEngine are
  unaffected; the INFO flow needs no driver change - both drivers parse INFO pairs generically before/after
  READY (serve/qfn_engine.py:1209-1212 via _ready_pump's queue, serve/server.py:1886-1891), and the engine
  emits the line at load, before READY (generate.cpp:16626). `/metrics` carries the flag with no change
  (serve/server.py:7024-7027). No other serve test pins the INFO set or /health's exact keys (over_allocated
  appears only in server.py and test_paul_kv_180k.py). The full serve suite is not in the plan's run list -
  the integration run should carry it (int-p3a precedent).
- **Locks / threads / stdout**: no new locks; the engine's blocks run single-threaded before READY;
  `protocol_printf` is one write(2) per line (protocol_out.hpp:109-124), safe before init (fd 1) and after;
  /health's lock-free `info.get` matches the existing pattern. No nested acquire of a non-reentrant lock.
- **Generated file**: serve/qfn_engine.py byte-identical (no diff). This tree has no engines/qfn/serve/server.py
  and no tools/saguaro/extract_qfn_engine.py (verified absent - the brief's generator route does not apply here;
  3b064de7d9 made qfn_engine.py the source, per int-p3a's review).
- **Tests exercise the change**: load_plan_test (34 checks) really runs the glue over the planner (I rebuilt
  and ran it); the PlanAtLoadPins are source pins (placement/lines, additive; F1 shows they do not pin the
  gate's demand figure). No test changed from answered to refused/fails; no weakened assertion - the test-file
  diff is purely additive and the rc5 WARNING pin (serve/test_paul_kv_180k.py:273-289) is untouched and passes.
- **No paths outside the repo, no secrets**: the new reads are /proc//sys probes on the target box (the engine's
  standard pattern); the diff carries no credentials. The review itself stayed inside the worktree (scratch/
  for the diff dumps and the rebuilt test binaries).
- **Commit hygiene**: 4 commits, each a named step; `git add` of named files only (the report was force-added
  past the shared info/exclude that names REPORT-*.md - the house way); no Co-Authored-By / Claude-Session /
  Assisted-by lines in any commit message.

## Plan conformance

The plan's numbered items, plus the manager's override note (binding) and the DECISIONS-ken-p3.md CHANGE it
cites. No PLAN-UPDATE / RCA file is named for this plan.

| item | what the plan requires | state |
|------|------------------------|-------|
| 1a | per-card total VRAM (cudaMemGetInfo totals) | done - f2b468c914, generate.cpp:3340-3358 |
| 1b | /proc/meminfo MemTotal + the cgroup limit | done - f2b468c914, generate.cpp:3367-3375 |
| 1c | NUMA nodes per card (core/numa_place.cpp) | done - f2b468c914, generate.cpp:3352 |
| 1d | ROCm TTM pages_limit (ttm, else amdgpu) | done - f2b468c914, generate.cpp:3385-3392 |
| 1e | Metal: the three CTX-3a figures (metal_compat) | done - f2b468c914, generate.cpp:3398-3417 (+ the metal CMake include path) |
| 1f | demand: the loaded pack's real dense/expert/KV sizes (Q16, not qwen4_fit's estimate) | done - f96bec7a28/f2b468c914: served_weight_bytes (native_dense.cpp:253), expert_layout().total, qsa_kv_bytes_per_cell x n_qsa_layers (generate.cpp:3440-3452); the guarantee point uses the loaded sizes (generate.cpp:8124-8127). Caveat: the gate's caller prices the manifest figure only - F1 |
| 1g | demand: P2's measured named overheads (load_overheads.hpp) | done with a documented stopgap - the fixtures' constant (load_plan.hpp:86-93, == 2237241754 exactly, pinned); the meter is unwired tree-wide (P2 item 4, not started per ref/P3-BREAKDOWN.md Q2), so no measured figure exists to charge; verification against measured loads listed as manager work 7. F2 - the manager rules |
| 1h | demand: --vision-loan-mib | done - f2b468c914, generate.cpp:3835-3843 (the server already passed it, serve/server.py:3645-3651; the engine rejected unknown flags before, generate.cpp:4022-4027, so this also fixes vision launches) |
| 1i | settings from p3-engine-settings (G, caps) | done - f2b468c914, plan_config_of (generate.cpp:3424-3433) |
| 2a | call mem::plan(); invalid -> one ERR-12 config_invalid line with the numbers, exit non-zero before the weights | overridden by the manager (never refuse over-allocation; refuse only the physically impossible - ref/DECISIONS-ken-p3.md). The physical refusal is implemented at the gate (generate.cpp:5443-5471, load_plan.hpp:139-156) but mis-prices the weights for native packs - F1, blocking |
| 2b | valid -> the plan table + "guaranteed G x context" (OBS-4) | done - f2b468c914, generate.cpp:8135-8139 |
| 2c | force_config hook left for p3-force | done - documented (load_plan.hpp:38-39; the planner has no forced field) |
| 3 | saguaro-qfn --plan --settings-file <config> [--json]: same function, no weights, no GPU kernels; JSON documented for p3-update-check / p3-setup-validity | done - f2b468c914, generate.cpp:4043-4192 (usage error 2 without --settings-file; exit 0/1/2; before protocol_init at 4194); the JSON is to_json's form (planner.hpp:594) and the report documents it field by field (REPORT:152-174) - I checked the shape against to_json |
| 4a | serve/test_paul_kv_180k.py (~:279): change the rc5 WARNING pin to the stop | overridden by the manager (over-allocation never refused): the pin STAYS - done per the override: untouched and passing (serve/test_paul_kv_180k.py:273-289), the new behaviour pinned beside it (PlanAtLoadPins, :304-405) |
| 4b | add a CPU test of the facts-to-plan glue | done - f96bec7a28, load_plan_test.cpp (34 checks) + its CMake seat (engines/qfn/CMakeLists.txt:542-548) |
| run | run ONLY the mem planner tests, the glue test, serve/test_paul_kv_180k.py | done - the report ran exactly those; I re-ran them (below) |
| report | REPORT with "Rules checked" + the card steps (CB1 on mangonel, mortar, Paul, the Mac; the impossible config's stop) | done - REPORT:192-217 (the 8 card/manager steps incl. CB1 on all four boxes), REPORT:240-255 (Rules checked) |
| override | the manager's note (binding): over-allocated NEVER refused; the load line warns with the numbers; /metrics + /health carry over_allocated; refuse only the physically impossible; setup offers a fitting value and accepts the user's | done - the gate checks kPhysicallyInfeasible only (generate.cpp:5464), the guarantee point never returns (pinned, test_paul_kv_180k.py:359-376), the flag rides INFO (generate.cpp:8139/8143) into /metrics (serve/server.py:7024-7027) and /health (:10728/10739). The Monitor page's red segment / top notice are 1.3.11's, out of scope (REPORT:26-28). The refusal half is F1 |

No item is outright absent; the two judgement calls are F1 (the refusal misfires on the production pack form -
blocking) and F2 (the overheads stopgap - the manager rules).

## Tests re-run by this review (CPU-only, one at a time, the plan's modules only)

| module | result |
|--------|--------|
| load_plan_test (rebuilt: g++ -std=c++20 -Wall -Wextra, rc 0, no warnings) | 34 checks OK - matches the report |
| mem_planner_test (rebuilt standalone, header-only lib) | 183 checks OK - matches the report |
| mem-plan CLI on tests/fixtures/mem_planner/{paul,mortar,mangonel,mac}.txt | 0 / 0 / 0 / 1 - matches the report and the int-p3a precedent |
| serve.test_paul_kv_180k (python -m unittest) | 18 tests OK (13 existing + 5 PlanAtLoadPins; the rc5 pin among them) - matches the report |

The engine's own code was not compiled here (no CUDA/HIP toolkit - and no GPU work of any kind was run: no
CUDA/HIP test binary, no engine, no nvidia-smi). The report's standalone syntax-check claim against the fake
CUDA shim is taken as stated; the full builds are manager work (below).

## GPU / card work owed to the manager (none run here; the report's list, re-verified as sound)

1. Builds: the engine on CUDA (Paul's sm_61 P40 and the CUDA boxes), HIP gfx906, Mac Metal (the new
   arena_budget.h include path); load_plan_test under the engine's ctest (SAGUARO_BUILD_TESTS).
2. CB1: each production config loads valid on mangonel, mortar, Paul, the Mac (`--plan` exit 0 + the table;
   a real load -> the guaranteed line + INFO over_allocated=0; /health + /metrics carry over_allocated: 0).
3. The impossible config stops with its numbers - **run this on a native pack after F1 is fixed**: as written
   the gate may not fire there (F1), and the check's own wording ("the arena is never allocated") is what F1
   breaks.
4. The over-allocated config warns and flags, never refuses (Paul 4Mx2 is load_plan_test's case): the WARNING
   with the numbers, INFO over_allocated=1 plan_shortfall_bytes=N, the load goes on, the flag in /health +
   /metrics.
5. --plan --json: the JSON parses and matches the table; feed it to p3-update-check / p3-setup-validity when
   those branches land.
6. The TTM pages_limit unit on the ROCm box; the Metal figures on the Mac (hw.memsize, arena_keep,
   recommendedMaxWorkingSetSize, iogpu.wired_limit_mb).
7. The overhead constants against measured loads (named_overhead_device_bytes(700) == 2237241754 until P2
   item 4 wires the meter) - and the manager's ruling on F2.
8. The vision loan on a real card (--vision-loan-mib from configs/vision-memory.json, counted inside the
   guarantee, D-031) - note this branch is also what makes the server's existing loan_args launchable at all
   (the engine refused the unknown flag before).
9. The integration run's full serve suite (the plan restricted this review to three modules; the additive
   INFO/health key is low-risk - no other serve test pins the INFO set or /health's keys - but the suite has
   not run against these commits).

Rules checked: CTX-3, CTX-3a, MEM-4, MEM-10, ERR-12, OBS-4, PLAT-5, CTX-8, MEM-13, CFG-1, CTX-7 (the SPEC rule
ids the change touches, ref/SPEC-saguaro.md - plans/arch-next/SPEC-saguaro.md is absent from this worktree),
plus the manager's binding override in ref/DECISIONS-ken-p3.md (its CHANGE supersedes CTX-3's "a load of an
invalid config stops" for over-allocation; PLAT-5's "refuse only what physically cannot run" stands and is F1's
yardstick). tools/review_lint.py: run on this file - OK.