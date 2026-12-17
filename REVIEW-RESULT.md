# REVIEW-RESULT - p3-plan-at-load (re-review after the fix run)

VERDICT: MERGE-WITH-NITS

Re-review of `git diff bcd95ddcbc54fccfb97f88c226f8a827bbb9d2b7..HEAD` (8 commits: the branch's four -
f96bec7a28 step 1, f2b468c914 steps 2-3, 3740e7bba6 step 4, 7dbd0a7c84 the report - then the first review
03ff8ffa1f, the two fix commits 8c25058cd4 (F1) and 90e654a880 (F3), and the FIX-REPORT 1d384d148e) against
PLAN-p3-plan-at-load.md (incl. the manager's binding override and ref/DECISIONS-ken-p3.md's CHANGE),
REPORT-p3-plan-at-load.md, the first REVIEW-RESULT.md and FIX-REPORT.md. The first review's one blocking
finding (F1) is FIXED and verified below; F2 stands as the manager's ruling (verified genuinely unwireable
here, not a coder skip); F3 is partially fixed (the cheap half, verified); F4 stands as a follow-up. One new
low finding (N1). 12 files, +1584/-160. Working tree clean; nothing edited by this review except this file.

## The fix run, verified

### F1 (was BLOCKING) - FIXED (8c25058cd4), verified

- The gate now computes `native_must` with `NativeDense::served_weight_bytes(o.native_dense_gguf,
  o.native_ple_key, native_must, err)` under `!o.native_dense_gguf.empty()` (generate.cpp:5487-5493) and
  prices the demand `plan_demand(g, o, pool_bytes + native_must, ...)` (generate.cpp:5494-5495), between the
  manifest's `pool_bytes` (5455) and the arena's malloc (5507) - the scope the first review pinned.
- The inputs are exactly the load's: `o.native_dense_gguf` is resolved before the gate by the `--native`
  block (generate.cpp:4758-4771: every shard plus the PLE shard), `o.native_ple_key` by 4754-4756;
  `NativeDense::load` runs under the same condition with the same two arguments (generate.cpp:5566-5567), and
  the skip set's `served_names` uses the same pair (5339-5340). The first review's sketch said
  `o.native_shards`; the gate's `o.native_dense_gguf` IS the load's shard set at that position (the FIX-REPORT
  names the difference and why it is the better choice) - verified: 4758-4771 only fills
  `native_dense_gguf` from `native_shards` + the PLE shard, and 4911-4914 validates the pair.
- The served set and the skipped set agree by construction: `served_weight_bytes` (native_dense.cpp:253-276)
  and `served_names` (187-196) apply the same filters (`eligible` 160-174, `native_mmvq_supported`, 2-D, the
  granule `alloc_bytes`), so every byte counted is a byte the arena gave up - no double count on the
  production path. The #326 corner (an unquantized PLE key, type outside eligible's {42,18,23,8}) stays in
  the arena and is counted once, by `pool_bytes` - consistent.
- A malformed GGUF at the gate is the hard error the neighbouring manifest reads already are (return 1 with
  the engine's line, 5490-5491); in practice `served_names` at 5339-5343 has already read the same headers
  successfully, so the path is defensive.
- The non-native (canonical) path is unchanged: `native_dense_gguf` empty -> `native_must` 0 -> the demand is
  `pool_bytes` exactly as before (behaviour with the feature OFF byte-identical).
- The gate pin is extended as the review asked and is correctly scoped: `gate_zone` is the source between the
  `pool_bytes` call and the arena's malloc (serve/test_paul_kv_180k.py:350-360), pinning the
  `served_weight_bytes(o.native_dense_gguf, o.native_ple_key, ...)` call and `pool_bytes + native_must` - the
  demand figure the first review's gap let through. A strengthening, not a weakening.

### F2 (was MEDIUM) - NOT FIXED; the manager's ruling stands, and the blocker is verified real

- Plan item 1's "P2's measured named overhead (load_overheads.hpp)" ships as the fixtures' constant:
  `kActivationOverheadBytes + --vram-reserve-mib` (load_plan.hpp:62-70), `named_overhead_device_bytes(700) ==
  2237241754` the production fixtures' `overhead_device` exactly (tests/fixtures/mem_planner/paul.txt),
  pinned (load_plan_test's constant checks).
- The live meter is genuinely unwireable from this branch - verified, not taken on trust: `OverheadMeter`'s
  constructor needs a `Ledger` + `Backend` (runtime/mem/include/saguaro/mem/load_overheads.hpp:83) and the
  header itself states "nothing in the engines calls the meter yet (the Ledger's engine wiring is PLAN-
  migration P2 item 4)" (load_overheads.hpp:8-10); ref/P3-BREAKDOWN.md Q2 (:27) records P2 items 3, 4, 5 as
  not started and "Waves A and B start without them except p3-host-arena and p3-conv-owned-kv" - plan-at-load
  is wave B and not among the exceptions. No measured figure exists anywhere to charge; wiring the meter here
  would be P2 item 4's job on another branch.
- So this is a dependency the plan's own wave structure routed around, not a coder skip: the demand does
  charge the named overhead, at the production figure P2's work measured, documented at the constant
  (load_plan.hpp:54-61), transparent in the report (REPORT:52-56) and the FIX-REPORT, with verification
  against a real card's measured deltas queued as manager work 7 (REPORT:213-215). The first review framed
  it the same way ("done with a documented stopgap ... the manager rules"); the FIX-REPORT answers exactly
  that framing. Conformance below marks item 1g done-with-stopgap; the manager's ruling on the constant (and
  on swapping it for the meter when P2 item 4 lands) is the open item, not a blocker.

### F3 (was LOW) - PARTIALLY FIXED (90e654a880), the cheap half verified

- The config-args loop no longer misreads a value equal to a flag name: keys must start with `--`, a value
  starting with `--` is not taken as a pair's value (generate.cpp:4079-4090) - pinned
  (test_paul_kv_180k.py:406).
- `--keep-canonical` is honoured for the manifest's skip set (the whole skip block under `!o.keep_canonical`,
  generate.cpp:4166-4178, mirroring the load's 5338), and the served bytes still ride the demand beside it
  (the load uploads them either way) - pinned (:404).
- `include_ple_key` is no longer hard-coded `true`: `ple_key = !o.no_ple` (generate.cpp:4165) mirrors the
  load's `--native` resolution (`native_ple_key` on, `--no-ple` off - 4754-4756), and the #326
  `keep_unquantized_ple_key` handling is mirrored (4174-4177, mirroring 5348) - both pinned (:403, :405).
- Not taken, and documented in the block (generate.cpp:4159-4160) and the FIX-REPORT: the 4096-sentinel
  ambiguity (a new Options field in the shared argv parser, a case the server's `--plan` invocation never
  hits), the `SAGUARO_HC_Q8` `add_hc_skip` mirror (env- and split-dependent), the head/embed conditional
  inserts (a corner no production config hits). All three touch only the advisory CLI's printed numbers - the
  load's own figures are the load's real ones - so the remainder stays LOW.

### F4 (was LOW) - NOT FIXED; a follow-up, as the first review framed it

The rc5 gd block (generate.cpp:8110-8138, byte-identical, its pin at serve/test_paul_kv_180k.py:273-289 kept
by the manager's override) and the plan block (8149-8178) are two independent log voices that can contradict
on one box. Reconciling them means touching the override-protected, pinned rc5 block or suppressing a pinned
line - the wrong move in a fix run. Harmless and additive (the INFO flag rides the plan's verdict only);
left for a deliberate follow-up. Carried as a nit.

## New finding

### LOW - N1: the gate still under-prices Qwen4's hc uploads - the same class as F1, bounded and narrow

- `NativeDense::load` uploads the hyper-connection Q8_0 copies AFTER the gate: the GGUF's own Q8_0 / Q4_K /
  Q6_K rows (native_dense.cpp:470-498) and, on the single-GPU default where `add_hc_skip` took the bf16 rows
  out of the arena (generate.cpp:5355-5357; `hc_q8_requested()` is always true on Qwen4,
  native_dense.cpp:55-64/647), the quantized-from-pack copies (507-543). They ride `allocated_` (537, 637),
  so the guarantee point counts them (generate.cpp:8162-8164) - but the gate's demand does not: the hc tensors
  are not in `eligible`'s suffix set (native_dense.cpp:160-174), so `served_weight_bytes` never counts them,
  and `pool_bytes` no longer holds their bf16 rows.
- Size: ~0.3-0.5 GiB on Qwen4 (40 layers x hc_attn/hc_ffn down+up, hc_dim = kHC x kN = 8192 by hc_lr 320 -
  compiled_geo.hpp:35/54, layout.cpp:53-56), i.e. ~1-2 % of a production must-stay set - an order below F1's
  native-dense gap (~2.7 GiB, generate.cpp:5335's comment).
- Consequence: in a narrow band (true must within ~0.5 GiB over a card's capacity), the gate passes and the
  load dies on `native dense (SAGUARO_HC_Q8): alloc ...` (native_dense.cpp:523-524) instead of the one
  ERR-12 numbers line - a bounded failure mode (the load errors out; nothing runs half-loaded), not a
  mis-refusal. The over-allocation flag path is unaffected (the guarantee point is correct).
- The first review did not flag this at the gate (F1 was the served set); the coder's F3 "not taken" list
  documented the hc mirror for --plan. The gate could mirror the `!multi_gpu` condition (it is known there),
  but pricing the hc uploads needs a new estimator (the Q8_0 sizes come from the canonical table's
  `ref.elements`, absent at the gate - the same reason `served_weight_bytes` reads GGUF headers only).
  Follow-up: an hc-bytes estimator beside `served_weight_bytes`, or accept the bounded gap and let the
  manager's card step 3 surface gross cases. Not blocking at this size.

## Verified clean (the brief's checklist, re-verified on the fix commits)

- **Fix-commit scope**: 8c25058cd4 + 90e654a880 touch exactly two engine blocks (the gate, the --plan block)
  + their pins; 1d384d148e is FIX-REPORT.md only (`git diff --stat 03ff8ffa1f..HEAD`: 3 files). No other
  behaviour moves.
- **Behaviour with the feature OFF / unchanged paths**: the non-native path's demand is unchanged (`native_must`
  0); the rc5 block byte-identical; the new engine output remains additive (plan table + the
  guaranteed/WARNING lines on stderr, one `INFO over_allocated=` protocol line in serve only, after
  `protocol_init` at generate.cpp:4212 and before READY); `/health`'s key absent until the engine says it
  (serve/server.py:10728/10739, the `is not None` check keeps a 0; older engines and MockEngine unaffected);
  `/metrics` carries the flag through the generic INFO spread (serve/server.py:7024-7027); both drivers parse
  INFO pairs generically (serve/server.py:1886-1891, serve/qfn_engine.py:1209-1212) - no driver change.
- **Generated file**: serve/qfn_engine.py byte-identical (0-byte diff). This tree has no
  engines/qfn/serve/server.py and no tools/saguaro/extract_qfn_engine.py - the brief's generator route does
  not apply here (3b064de7d9 made qfn_engine.py the source, per int-p3a's review).
- **Locks / threads / stdout**: no new locks in the fix commits; the engine's blocks run single-threaded
  before READY; `protocol_printf` is one write(2) per line; /health's lock-free `info.get` matches the
  existing pattern. No nested acquire of a non-reentrant lock.
- **Tests exercise the change**: the gate pin now pins the demand's figure (the F1 gap closed); the --plan
  pin tracks the new sources; load_plan_test (34) and mem_planner_test (183) run the glue and the planner
  (I rebuilt and ran both). No test changed from answered to refused; no weakened assertion - the two pin
  edits are strengthenings the first review's own fix sketches asked for, and the rc5 WARNING pin
  (serve/test_paul_kv_180k.py:273-289, the `assertNotIn("return 1;")` at :285) is untouched and passes.
- **The override honoured**: the gate checks `kPhysicallyInfeasible` only (load_plan.hpp:48-51 - the one
  refusal is `dl.must > dl.capacity`; a plan with no device lines reads over-allocated, never a refusal); the
  guarantee point never returns (pinned, test_paul_kv_180k.py:381-383); the flag rides INFO
  (generate.cpp:8171/8175) into /metrics and /health. The Monitor page's red unbacked segment and top notice
  (1.3.11's) are not in this tree (verified: no `ctx-bar-unbacked` anywhere) and out of this plan's numbered
  items - the branch delivers the flag they will read (REPORT:26-28). The caps sub-case (a cap-only shortfall
  refuses today: the caps cut capacity, planner.hpp:308-312, and the gate refuses) stays the manager's
  ruling, as the first review left it.
- **No paths outside the repo, no secrets**: the engine's reads are /proc//sys probes on the target box (the
  standard pattern); the diff carries no credentials. This review stayed inside the worktree (scratch/
  review2/ for the diff dump and the rebuilt test binaries).
- **Commit hygiene**: every commit a named step; `git add` of named files only; no Co-Authored-By /
  Claude-Session / Assisted-by lines in any message.

## Plan conformance

The plan's numbered items, plus the manager's override note (binding) and the DECISIONS-ken-p3.md CHANGE it
cites. No PLAN-UPDATE / RCA file is named for this plan.

| item | what the plan requires | state |
|------|------------------------|-------|
| 1a | per-card total VRAM (cudaMemGetInfo totals) | done - f2b468c914, generate.cpp:3340-3358 (device restored; a card the driver cannot read is skipped) |
| 1b | /proc/meminfo MemTotal + the cgroup limit | done - f2b468c914, generate.cpp:3367-3375 |
| 1c | NUMA nodes per card (core/numa_place.cpp) | done - f2b468c914, generate.cpp:3352 |
| 1d | ROCm TTM pages_limit (ttm, else amdgpu) | done - f2b468c914, generate.cpp:3385-3392 |
| 1e | Metal: the three CTX-3a figures | done - f2b468c914, generate.cpp:3398-3417 (+ the metal CMake include path, engines/qfn/metal/CMakeLists.txt) |
| 1f | demand: the loaded pack's real dense/expert/KV sizes (Q16, not qwen4_fit's estimate) | done - f96bec7a28/f2b468c914: served_weight_bytes (native_dense.cpp:253), expert_layout().total, qsa_kv_bytes_per_cell x n_qsa_layers (generate.cpp:3462-3463); the guarantee point uses the loaded sizes (8162-8164); the gate now prices arena + served (F1 fixed, 8c25058cd4). N1: the hc uploads stay unpriced at the gate (low, bounded) |
| 1g | demand: P2's measured named overheads (load_overheads.hpp) | done with a documented stopgap - the production fixtures' measured overhead_device exactly (load_plan.hpp:62-70, == 2237241754, pinned); the live meter is unwireable from this branch (load_overheads.hpp:8-10/:83; P2 item 4 unstarted, ref/P3-BREAKDOWN.md Q2; wave B starts without it); verification against measured loads is manager work 7. F2 - the manager's ruling is the open item |
| 1h | demand: --vision-loan-mib | done - f2b468c914, generate.cpp:3835-3843 (the server already passed it, serve/server.py:3645-3651; the engine refused the unknown flag before, so this also fixes vision launches) |
| 1i | settings from p3-engine-settings (G, caps) | done - f2b468c914, plan_config_of (generate.cpp:3441-3451) |
| 2a | call mem::plan(); invalid -> one ERR-12 config_invalid line with the numbers, exit non-zero before the weights | overridden by the manager (never refuse over-allocation; refuse only the physically impossible - ref/DECISIONS-ken-p3.md). The physical refusal is implemented at the gate (generate.cpp:5470-5502, load_plan.hpp:48-51) and now prices the full must-stay set on the native form (F1 fixed, 8c25058cd4, pin extended) |
| 2b | valid -> the plan table + "guaranteed G x context" (OBS-4) | done - f2b468c914, generate.cpp:8167-8171 |
| 2c | force_config hook left for p3-force | done - documented (load_plan.hpp:14-15, 5468-5469; the planner has no forced field) |
| 3 | saguaro-qfn --plan --settings-file <config> [--json]: same function, no weights, no GPU kernels; JSON documented for p3-update-check / p3-setup-validity | done - f2b468c914 + 90e654a880 (the F3 skip mirrors), generate.cpp:4050-4208 (usage error 2 without --settings-file; exit 0/1/2; before protocol_init); the JSON is to_json's form (planner.hpp:594) and the report documents it field by field (REPORT:152-174) |
| 4a | serve/test_paul_kv_180k.py (~:279): change the rc5 WARNING pin to the stop | overridden by the manager (over-allocation never refused): the pin STAYS - untouched and passing (serve/test_paul_kv_180k.py:273-289), the new behaviour pinned beside it (PlanAtLoadPins, :304-417) |
| 4b | add a CPU test of the facts-to-plan glue | done - f96bec7a28, load_plan_test.cpp (34 checks) + its CMake seat (engines/qfn/CMakeLists.txt:546-548) |
| run | run ONLY the mem planner tests, the glue test, serve/test_paul_kv_180k.py | done - the report ran exactly those; I re-ran them (below) |
| report | REPORT with "Rules checked" + the card steps (CB1 on mangonel, mortar, Paul, the Mac; the impossible config's stop) | done - REPORT:192-217 (the 8 card/manager steps incl. CB1 on all four boxes), REPORT:240-255 (Rules checked); the FIX-REPORT adds the re-run instruction for card step 3 on a native pack |
| override | the manager's note (binding): over-allocated NEVER refused; the load line warns with the numbers; /metrics + /health carry over_allocated; refuse only the physically impossible; setup offers a fitting value and accepts the user's | done - the gate checks kPhysicallyInfeasible only (generate.cpp:5496), the guarantee point never returns (pinned, test_paul_kv_180k.py:381-383), the flag rides INFO (8171/8175) into /metrics (serve/server.py:7024-7027) and /health (:10728/10739). The Monitor page's red segment / top notice are 1.3.11's, not in this tree, out of this plan's numbered items (REPORT:26-28). The caps sub-case stays the manager's ruling |

No item is outright absent; the two judgement calls are F2 (the overheads stopgap - the manager's ruling, the
blocker verified real) and N1 (the bounded hc gap at the gate - a follow-up).

## Tests re-run by this review (CPU-only, one at a time, the plan's modules only)

| module | result |
|--------|--------|
| load_plan_test (rebuilt: g++ -std=c++20 -Wall -Wextra, rc 0, no warnings) | 34 checks OK - matches the report |
| mem_planner_test (rebuilt standalone, header-only lib) | 183 checks OK - matches the report |
| mem-plan CLI on tests/fixtures/mem_planner/{paul,mortar,mangonel,mac}.txt | 0 / 0 / 0 / 1 - matches the report and the int-p3a precedent |
| serve.test_paul_kv_180k (python3 -m unittest) | 18 tests OK (13 existing + 5 PlanAtLoadPins; the rc5 pin among them) - matches the report |

The engine's own code was not compiled here (no CUDA/HIP toolkit - and no GPU work of any kind: no CUDA/HIP
test binary, no engine, no nvidia-smi). The fix commits' blocks were syntax-checked by the coder against the
fake CUDA shim (scratch/blocks_check.cpp); the full builds are manager work (below).

## GPU / card work owed to the manager (none run here; the report's list, updated for the fix run)

1. Builds: the engine on CUDA (Paul's sm_61 P40 and the CUDA boxes), HIP gfx906, Mac Metal (the new
   arena_budget.h include path); load_plan_test under the engine's ctest (SAGUARO_BUILD_TESTS). The fix
   commits' two changed blocks (the gate's served-bytes computation, the --plan block's skip handling) must
   ride the build - the fake-shim syntax check is not a build.
2. CB1: each production config loads valid on mangonel, mortar, Paul, the Mac (`--plan` exit 0 + the table;
   a real load -> the guaranteed line + INFO over_allocated=0; /health + /metrics carry over_allocated: 0).
3. The impossible config stops with its numbers - **re-run on a native pack after F1** (the FIX-REPORT's own
   instruction): the demand now carries the served bytes, so the check's "the arena is never allocated"
   wording holds on the production pack form; N1's narrow band (a Qwen4 box within ~0.5 GiB of the boundary)
   would show the native-dense alloc error instead of the ERR-12 line - a gross case still gets the line.
4. The over-allocated config warns and flags, never refuses (Paul 4Mx2 is load_plan_test's case): the WARNING
   with the numbers, INFO over_allocated=1 plan_shortfall_bytes=N, the load goes on, the flag in /health +
   /metrics.
5. --plan --json: the JSON parses and matches the table; feed it to p3-update-check / p3-setup-validity when
   those branches land.
6. The TTM pages_limit unit on the ROCm box; the Metal figures on the Mac (hw.memsize, arena_keep,
   recommendedMaxWorkingSetSize, iogpu.wired_limit_mb).
7. The overhead constants against measured loads (named_overhead_device_bytes(700) == 2237241754 until P2
   item 4 wires the meter) - and the manager's ruling on F2 (the constant vs the meter) and on the caps
   sub-case (a cap-only shortfall refuses today).
8. The vision loan on a real card (--vision-loan-mib from configs/vision-memory.json, counted inside the
   guarantee, D-031) - this branch is also what makes the server's existing loan_args launchable at all.
9. The integration run's full serve suite (the plan restricted this review to three modules; the additive
   INFO/health key is low-risk - no other serve test pins the INFO set or /health's keys - but the suite has
   not run against these commits).
10. N1's follow-up decision: an hc-bytes estimator at the gate, or accept the bounded gap.

Rules checked: CTX-3, CTX-3a, MEM-4, MEM-10, ERR-12, OBS-4, PLAT-5, CTX-8, MEM-13, CFG-1, CTX-7 (the SPEC rule
ids the change touches, ref/SPEC-saguaro.md - plans/arch-next/SPEC-saguaro.md is absent from this worktree),
plus the manager's binding override in ref/DECISIONS-ken-p3.md (its CHANGE supersedes CTX-3's "a load of an
invalid config stops" for over-allocation; PLAT-5's "refuse only what physically cannot run" stands and is
the gate's yardstick). tools/review_lint.py: run on this file - OK.

REVIEW-RESULT.md the only file written and committed; no code edited; no GPU, no engine, no nvidia-smi;
relative paths only; scratch/review2/ for the diff dump and the rebuilt test binaries; no sub-agents; no
questions asked; no cd .., no git stash; named-path commit, no git add -A; no attribution lines.