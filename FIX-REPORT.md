# FIX-REPORT - p3-plan-at-load (the review's fixes)

Fixes run for REVIEW-RESULT.md (VERDICT: FIX-FIRST, commit 03ff8ffa1f) against this branch. Every finding is
answered below: what changed, or why not. Two commits, each a named fix with its pins:

| commit | what |
|--------|------|
| 8c25058cd4 | F1 (blocking): the physical gate prices the must-stay weights with the natively served matrices' bytes + the extended gate pin |
| 90e654a880 | F3 (low, the cheap half): --plan's estimate stops drifting from the load's in three places + the updated/extended --plan pin |

F2 (medium) and F4 (low) are not code changes in this run; the reasons are under each finding.

## F1 (BLOCKING) - FIXED (8c25058cd4)

The finding: the physical gate planned over `pool_bytes` alone and never added the natively served dense
matrices, so on a native (production) pack - where the skip set empties the arena of them and
`NativeDense::load` uploads them to the card after the gate - `dl.must` was far too small and
`load_verdict`'s `must > capacity` refusal was near-dead: a config whose full must-stay weights do not fit a
card after the overheads and the caps passed the gate, the arena was allocated, and the load ran or died on a
generic cudaMalloc error instead of the one ERR-12 numbers line.

What changed, in `engines/qfn/src/program/generate.cpp`'s gate (between the manifest's `pool_bytes` and the
arena's malloc, where the review pinned it):

- The gate now computes `native_must` with `NativeDense::served_weight_bytes(o.native_dense_gguf,
  o.native_ple_key, native_must, err)` when the load will upload them (`!o.native_dense_gguf.empty()` - the
  same condition `NativeDense::load` itself runs under, native or not, keep-canonical or not), and the demand
  is `plan_demand(g, o, pool_bytes + native_must, experts)`. The served set's figures are the ones
  `--plan` already used and the guarantee point counts after the load (`arena_bytes +
  native_dense.allocated_bytes()`), so the three moments now price the same set.
- The review's sketch said `o.native_shards` + the load's `native_ple_key`; the gate takes `o.native_dense_gguf`
  instead, which at the gate's position IS the load's shard set: the load's `--native` block resolves
  `native_dense_gguf` from `native_shards` plus the PLE shard, and the load's own skip set (`served_names`) is
  built from those same two values. Pricing exactly what `load` uploads is the point of the fix, so the gate
  takes exactly what `load` takes. A malformed GGUF at the gate is the hard error the neighbouring manifest
  reads already are (the engine's line, return 1) - the load would fail on the same file a few lines later.
- The gate's comment block now says what the demand carries (arena + served bytes), why the arena alone
  under-prices a native pack, and points at the guarantee point's figures.
- `serve/test_paul_kv_180k.py`'s gate pin is extended as the review asks - the gap that let F1 through (the
  pins checked the gate's position, its one verdict and its lines, but not the demand's figure) is closed:
  a `gate_zone` scoped between the `pool_bytes` call and the arena's malloc now pins the
  `served_weight_bytes(o.native_dense_gguf, o.native_ple_key, ...)` call and `plan_demand(g, o, pool_bytes +
  native_must, ...)` beside the existing position/lines/verdict pins. The rc5 pin and every other pin are
  untouched.

The caps sub-case (the review's note for the manager) is UNCHANGED and stays the manager's: the planner
charges the user's caps into capacity (MEM-10) and the gate refuses `kPhysicallyInfeasible`, so a cap-only
shortfall refuses today; whether a cap-only shortfall should instead warn+flag (the DECISIONS CHANGE's
"physically cannot run" reading) is the manager's ruling, not this fix's - the review's point stands either
way: the arena-only figure was wrong, and it is now the full must-stay set the test prices.

Consequence for the manager's card step 3 ("the impossible config stops with its numbers ... the arena is
never allocated"): on a native pack with a cap under the full weights but above the arena's bytes the gate now
fires, so the check's own wording holds on the production pack form - but step 3 must be RE-RUN on a native
pack after these commits (the review's instruction; see "GPU work owed" below).

## F2 (MEDIUM) - NOT FIXED; the manager rules (as the review itself says)

Plan item 1's "P2's measured named overheads (load_overheads.hpp)" shipped as the fixtures' constant
(`kActivationOverheadBytes + --vram-reserve-mib`, == 2237241754 exactly, pinned). There is no measured figure
anywhere to charge: `OverheadMeter` (runtime/mem/include/saguaro/mem/load_overheads.hpp:81) needs a `Ledger`
+ `Backend` the engine does not have, nothing in the tree calls the meter, and its wiring is P2 item 4's
unstarted job (ref/P3-BREAKDOWN.md Q2) - a different branch's work. The stopgap is documented in the glue
(load_plan.hpp:54-69), pinned (load_plan_test's constant checks, PlanAtLoadPins), transparent in the report
(REPORT:52-56), and listed as manager work item 7 (verification against measured loads). Replacing the
constant with a guess would be worse than the documented stopgap; the review leaves the ruling to the manager
("the manager may rule it a second blocking item - the verdict is FIX-FIRST either way (F1)"). No change here.

## F3 (LOW) - PARTIALLY FIXED (90e654a880): the cheap nits taken, the rest documented

Fixed in the `--plan` block of `engines/qfn/src/program/generate.cpp`:

1. **The overlapping-pairs config-args loop**: a value is never a key (elements not starting with `--` are
   skipped) and a value that starts with `--` is not taken as a pair's value - a value that happens to equal a
   flag name is no longer misread as one.
2. **`--keep-canonical` is honoured for the manifest's skip set**, the way the load does (the load's whole
   skip block sits under `!o.keep_canonical`): with the flag the arena's pool is priced whole, and the
   natively served bytes still ride the demand beside it (the load uploads them either way).
3. **`include_ple_key` is no longer hard-coded `true`**: `ple_key = !o.no_ple` mirrors the load's `--native`
   resolution (`native_ple_key` on, `--no-ple` off - the load's native block at generate.cpp:4736-4738), and
   the load's #326 `keep_unquantized_ple_key` handling (a native pack's unquantized PLE key stays in the
   arena, taken out of the skip) is mirrored, so the two skip sets agree on the production path.
4. The `--plan` pin is updated to the new sources and extended (ple_key in the `served_weight_bytes` call,
   the `keep_canonical` gate, `keep_unquantized_ple_key`, the loop's key guard).

Not taken, and why:

- **The 4096-sentinel ambiguity** (an explicit `--max-context 4096` vs the struct default, generate.cpp's
  config-args block): the fix needs a new `Options` field (a `max_context_given` like `prefill_chunk_given`)
  set in the shared argv parser - an edit the fake-shim syntax check does NOT cover (the parser is outside
  the harness; generate.cpp cannot compile here), for a case the server's own invocation (`--plan` with only
  `--settings-file`, the config carrying the context) never hits, and the code's comment already names the
  assumption. The review calls it cosmetic. Risk over benefit: left.
- **The `SAGUARO_HC_Q8` `add_hc_skip` mirror**: env- and multi-GPU-split-dependent (the load's condition
  includes `!multi_gpu`, a figure `--plan` does not know); documented in the block's comment as staying the
  load's.
- **The head/embed conditional inserts** (the load skips `output.weight` under `!o.native_head_gguf.empty()`
  and `token_embd.weight` under the pack layout's `native` flag): under `--plan`'s `--native` branch
  `native_head_gguf` always resolves to the preset, so the `output.weight` insert already matches the load;
  mirroring the `token_embd.weight` condition would mean reordering `--plan`'s expert-layout load before the
  manifest block, for a corner (a canonical pack launched with `--native`) the review did not flag and no
  production config hits. Left; noted here for the record.

## F4 (LOW) - NOT FIXED; a follow-up, as the review itself frames it

The two independent log voices at load (the rc5 gd block's WARNING and the plan block's WARNING) can
contradict on one box. Reconciling them means touching the rc5 block - which the manager's override keeps
byte-identical and whose pin (serve/test_paul_kv_180k.py:273-289) stays by that override - or suppressing
one of the two lines, which changes pinned output. The review's own words: "the two voices should be
reconciled in a follow-up so the log says one thing"; the collision is harmless and additive (the INFO flag
rides the plan's verdict only). A fix run is the wrong place to move a pinned, override-protected line: left
for a follow-up that can reconcile both voices deliberately.

## Tests (CPU-only, one at a time, the plan's modules only; no GPU, no engine, no nvidia-smi)

| module | result |
|--------|--------|
| load_plan_test (rebuilt: g++ -std=c++20 -Wall -Wextra -I engines/qfn/include -I runtime/mem/include) | 34 checks OK |
| mem_planner_test (rebuilt standalone: g++ -std=c++20 -Wall -Wextra -I runtime/mem/include) | 183 checks OK |
| mem-plan CLI (rebuilt from runtime/mem/src/plan_main.cpp) on tests/fixtures/mem_planner/{paul,mortar,mangonel,mac}.txt | 0 / 0 / 0 / 1 |
| serve.test_paul_kv_180k (python -m unittest, run after each of the two commits) | 18 tests OK both times |

The engine's own code was not compiled (no CUDA/HIP toolkit): the two changed blocks (the gate, the --plan
block) were syntax-checked standalone against the fake CUDA shim - scratch/blocks_check.cpp mirrors them
verbatim (-std=c++20 -Wall -Wextra, rc 0, no warnings; the harness's pre-existing return-type warning is gone
with this run's return additions). The full builds are owed to the manager (below).

## GPU / card work owed to the manager (none run here)

The review's 9-item list stands; this run touches three of its items:

1. **Builds** (review item 1): the engine build must carry the two changed blocks (the gate's served-bytes
   computation, the --plan block's skip handling) - the fake-shim syntax check is not a build.
2. **The impossible config's stop** (review item 3): RE-RUN ON A NATIVE PACK after these commits - before
   the fix the gate might not fire there (F1); now the demand carries the served bytes, so the check's
   "the arena is never allocated" wording holds on the production pack form.
3. **The overhead constants against measured loads** (review item 7): still open, with F2's ruling.

## Rules checked

- **No GPU anywhere**: no CUDA/HIP test binary, no engine, no nvidia-smi; the engine's code was
  syntax-checked against the fake CUDA shim only; every artifact under scratch/ (scratch/fixrun/).
- **Worktree containment**: relative paths only; nothing read, listed or written outside the worktree; no
  cd, no git stash, no pkill -f / pgrep -f; no sub-agents; no questions asked (unattended).
- **The plan's test modules only, one at a time**: load_plan_test (34), mem_planner_test (183), the mem-plan
  CLI on the four fixtures (0/0/0/1), serve.test_paul_kv_180k (18) - each its own run.
- **Commit after each fix**: `git add` of the named files only (never `-A`), no Co-Authored-By /
  Claude-Session / Assisted-by lines.
- **No test weakened**: the rc5 WARNING pin and every existing test pass unchanged; the two pin changes are
  the ones the review's own fix sketches asked for (the gate pin's demand figure, the --plan pin's new
  sources), and each was run green against the changed code.
- **The manager's override applied** (ref/DECISIONS-ken-p3.md): over-allocation warns and flags, never
  refuses; the gate still checks `kPhysicallyInfeasible` only (pinned); the caps semantics stays the
  manager's to confirm (F1's note).
- **serve/qfn_engine.py not touched** (not needed: this tree's INFO parsing is generic in both drivers, and
  no server-side file changed in this run).