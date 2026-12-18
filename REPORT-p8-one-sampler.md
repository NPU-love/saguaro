# REPORT-p8-one-sampler — P8 item 1: one sampler for every engine (library + QFN switched, others listed)

Branch `saguaro/q1-p8-one-sampler`, base `8136ddd990` (int-14b review). Every step of
`PLAN-p8-one-sampler.md` is committed; the working tree is clean. CPU-only throughout — no GPU, no engine
build, no `nvidia-smi`. This file is force-added past the shared `info/exclude` that names `REPORT-*.md`
(line 28), the house way; the plan line "REPORT-p8-one-sampler.md untracked" is overridden by this plan's
standing instruction to write and commit the report — disclosed here.

Commits: `8a1c83180f` (step 1, the library + tests + CMake), `94f46e9452` (step 2, the QFN port), this
report (steps 3–5: the five-engine list, the test/compile-check record, the GPU-owed list).

## Summary

- **`runtime/sample/` added**: the one sampler — header-only `saguaro::sample` (6 headers: types, rng, mask,
  chain, accept, sampler), 4 test files, `maya_sample` INTERFACE target out of the test guard, 2 ctest
  modules. The chain is QFN's, transcribed: `logit_bias -> penalties -> top_k -> top_p -> min_p ->
  temperature -> pick` (llama.cpp issue #53, ONE penalties stage first, temperature AFTER the truncation
  filters), #9485's temperature floor, the counter Philox, the mask hook, and BOTH exact acceptance methods
  (D-010: the method comes from the temperature, no user switch, no distribution-bending acceptance).
- **QFN switched by ALIAS, not reimplementation**: `strata::kernels::SamplerParams` IS
  `saguaro::sample::Params` (the same type — the engine's int-word parameter memcpy, aggregate
  initialisations and device call sites are unchanged); `kSampleTempFloor` / `sampler_greedy_request` /
  `penalty_rows` delegate to the runtime; `sampler_parity.cpp`'s host twins now delegate to the runtime's
  rng, so the GPU parity test pins the device kernel against the library every engine will sample through.
- **Bit-identity proven over recorded logits**: the recorder ran the tree's OWN pre-port host mirrors
  against the library over 205 entries (54 philox, 378 gumbel, 3 injected fixtures, 615 picks) with
  **0 mismatches**; `recorded_logits.inc` pins the recording; the chain test replays it (1578 checks) and
  the accept test runs the library against the engine's own `spec_prob.hpp` twin over a 20000-case battery
  (118331 checks) plus the distribution-invariance chi-square at temperatures {0, 0.6, 1.0, 1.5}.
- **The five other engines are LISTED, not switched** (they switch in P7): DS4, GLM, IK2, HY4, MM3 — each
  section below says what its sampler does differently and what switching it would change.
- **Final tree:** cmake configure rc 0, full CPU build **232/232 rc 0**, ctest `sample_chain_test` Passed,
  ctest `sample_accept_test` Passed; `serve/qfn_engine.py` and `engines/qfn/serve/server.py` 0-line diffs
  from base. GPU work is owed to the manager (listed below — no nvcc/hipcc on this host).

## Step 1 — `runtime/sample/` (commit `8a1c83180f`)

### The library (`runtime/sample/include/saguaro/sample/`, namespace `saguaro::sample`)

| file | what it holds |
|---|---|
| `types.hpp` | `Params` — field-for-field, same order, same defaults and types as QFN's `SamplerParams` (P7 aliases the other engines onto it); `kSampleTempFloor` (#9485); `greedy_request`; `Where` + `LogitsWindow` (the decode step's logits window, `cell_at(row, cell)` — cell 0 is the target's own row, cells 1.. the verify window's drafts) |
| `rng.hpp` | `philox_uniform` / `gumbel_exp` (transcriptions of QFN's kernels and their pinned host twins); `CounterRng` over the four disjoint Philox counter spaces `kCtrPick` / `kCtrAccept` / `kCtrResid` / `kCtrDraft` — a row's pick is a pure function of (seed, counter, position), no stream state |
| `mask.hpp` | the grammar / JSON-schema `MaskHook`, applied in the selection's and the greedy scan's candidate skip; `nullptr` skips nothing — QFN passes no hook today, which keeps the reference engine bit-identical |
| `chain.hpp` | the chain, host reference: `select_row` / `cut_keep` / `row_probs` / `tail_pick` / `greedy_row` / `sample_row` / `sample_rows` / `penalty_rows` — every line a transcription of `sampler.cu`'s kernels and `sampler_parity.cpp`'s mirrors, including the -inf-seeded scans, the lowest-index tie rule, the sentinel round and the -inf/NaN/subnormal edges |
| `accept.hpp` | the speculative-acceptance step, BOTH methods exact (D-010): exact match (accept iff the draft equals the target's own token) and rejection (accept with min(1, p/q), else resample `norm(max(0, p - q))`); "no q means point mass, never q = 0" (the llama.cpp #29924 class); `verify_row` / `verify_rows` (the greedy branch emits the argmax — a q list is irrelevant there); `accept_method` keyed by temperature, never a user switch |
| `sampler.hpp` | `Sampler`: the `Backend` function table (the engine's device launch: `sample_tokens` / `sample_tokens_spec`) + the host-reference dispatch; `sample()` takes params one-per-row or a single broadcast request (QFN's shape); `verify()` runs the window driver |

Design decisions worth pinning:

- The mask hook is passed SEPARATELY from `Params` (not a field) so QFN's struct stays field-identical and
  the device path is untouched — the hook is the runtime's seam for P7's grammar work.
- `verify_rows` branches on `greedy_request` FIRST: a greedy request's window emits the argmax (no Philox
  draw — `row_probs` at T=0 is meaningless, inv_t = 0), and exact match compares the draft against it. That
  is the engine's greedy path (DS4's equality scan, GLM/IK2's per-row pick), not the sampled verify path.
- The lossy fast acceptance is NOT here: D-010's seam is Turbo's (D-034), and nothing in `accept.hpp` bends
  a distribution.

### The tests (`runtime/sample/tests/`)

- `fixture_lcg.hpp` — the shared splitmix64 logit/history source + the injection kinds (plain, -inf, NaN,
  +inf, zero, -0, subnormal, big, neg-big, tie).
- `record_logits_gen.cpp` — the recorder: runs the tree's OWN host mirrors (`host_philox_uniform`,
  `host_gumbel_exp`, `mirror_select`, `mirror_pick`, `sampled_k`, extracted verbatim from
  `sampler_parity.cpp` at base, plus a transcription of `sampler_greedy_kernel`) against
  `saguaro::sample` on every fixture, requires agreement on EVERY row and RNG value, and only then writes
  `recorded_logits.inc`. Result: **205 entries (54 philox, 378 gumbel), 3 fixtures, 615 picks, 0
  mismatches**. Not built by CMake — a one-shot recorder, kept so the recording is reproducible; its
  header documents the regeneration recipe (step 2 re-pointed it at the pre-port twins in git).
- `recorded_logits.inc` — the recording: the reference engine's math's picks, pinned.
- `sample_chain_test.cpp` (**1578 checks**) — replays the recording through the library; the order's
  observability against a temperature-first counterexample (a wrong-order sampler still returns a valid
  token — only the distribution-level comparison tells them apart, and the fixture makes top_p's CUT
  differ); the penalty shape (repeat MULTIPLIES non-positive and DIVIDES positive; presence is the boolean
  `float(count > 0)`, checked at counts 0/1/5); `penalty_rows`; the mask hook; the greedy floor's edges
  (-inf / NaN / zero / subnormal rows, ties, the 0 fallback); `Sampler`'s host dispatch (broadcast and
  per-row params spans).
- `sample_accept_test.cpp` (**118331 checks**) — (1) THE TWIN: `saguaro::sample`'s acceptance math against
  the engine's own `strata::core::spec_prob.hpp` (`spec_pick` / `spec_sample` / `spec_verify_row`) bit for
  bit over **20000 randomized cases** (point-mass rows, list q, rolled supports, drafts in and outside
  p's support, p == q's rounding, the residual's zero clamp); (2) THE RULES: the point-mass accept
  probability, `p(d) = 0` never accepts, `u*q < p`, the residual is never the draft, the accepted prefix is
  the leading run, the bonus row, the method from the temperature (0 / NaN / 0.6 / greedy-flag); (3) THE
  DISTRIBUTION IS UNCHANGED (ARCH 8's statistical test, on the CPU): chi-square of the emitted-token
  frequencies against the chain's own p at temperatures {0, 0.6, 1.0, 1.5}, against two adversarial
  drafters (a delta at a mid-list token, and p rolled by one with the drafts DRAWN FROM q — the theorem
  needs d ~ q):

  | T | direct chi2 | verify chi2 | df | bound (4·df+60) |
  |---|---|---|---|---|
  | 0.0 | 0.0 | 0.0 | 1 | 64 |
  | 0.6 | 8.8 | 3.5 | 13 | 112 |
  | 1.0 | 13.9 | 6.8 | 13 | 112 |
  | 1.5 | 6.1 | 3.1 | 13 | 112 |

  Every statistic sits near its df's mean — a bent acceptance (the q = 0 bug, a temperature read before the
  cut, a draft drawn from the wrong law) would land at multiples of N = 40000, not of sqrt(N).

### CMake

`maya_sample` INTERFACE library (include `runtime/sample/include`, links `maya_warnings`) defined OUT of
the `MAYA_BUILD_TESTS` guard beside `maya_mem_planner` — P7's engines link it without tests. Both test
modules under the guard with `add_test` (the accept test takes `engines/qfn/include` for the twin).

## Step 2 — QFN switched onto it (commit `94f46e9452`)

QFN is the reference engine: greedy and seeded output must be bit-identical to before. The port therefore
ALIASES rather than reimplements:

- `engines/qfn/include/strata/kernels/sampler.hpp` now includes `saguaro/sample/chain.hpp` and aliases the
  four host-side symbols: `using SamplerParams = saguaro::sample::Params` — the SAME TYPE, not a copy of
  it, so `sampler.cu`'s int-word parameter memcpy (:811), its `SamplerParams{}` aggregate initialisations
  (:1340/:1386) and every call site's exact spelling are unchanged; `kSampleTempFloor =
  saguaro::sample::kSampleTempFloor` (#9485's value, one home); `sampler_greedy_request` delegating to
  `saguaro::sample::greedy_request` (the same expression it has always been); `using
  saguaro::sample::penalty_rows` (chain.hpp's copy is the engine's, moved unchanged).
- `types.hpp` gained the `SAGUARO_SAMPLE_HD` marker (`__host__ __device__` under `__CUDACC__`/`__HIPCC__`,
  empty elsewhere) and marks ONLY `greedy_request` — the kernels' device call sites
  (`sampler.cu:869/965/1253/1351`) are unchanged. `chain.hpp`'s `std::vector`-using helpers stay
  host-only BY DESIGN: the device path is the engine's own kernel launch, registered through
  `Sampler::Backend`.
- `engines/qfn/src/kernels/sampler_parity.cpp`: `host_philox_uniform` / `host_gumbel_exp` now DELEGATE to
  `saguaro::sample::philox_uniform` / `gumbel_exp` (the independent `PhiloxRound` struct is gone), so the
  GPU parity test pins the DEVICE kernel against the library. The recorder's regeneration recipe now
  extracts the pre-port twins from git base `8136ddd990` (re-extracting from the working tree would
  compare the library against itself); re-run against those, it still records **205 entries, 0 mismatches,
  and reproduces the committed `recorded_logits.inc` byte for byte**.
- `engines/qfn/CMakeLists.txt`: `runtime/sample/include` beside `runtime/mem`'s (directory scope on
  purpose: the engine, its tests and the parity programs compile against the alias; header-only — nothing
  links or compiles a `runtime/sample` source).

Verification (no nvcc/hipcc on this host — see "GPU owed"):

- A syntax-check TU exercises the alias layer exactly as the engine does —
  `is_same<strata::kernels::SamplerParams, saguaro::sample::Params>`, floor equality, the 14-field
  aggregate init, `sampler_greedy_request` for 0.0 / NaN / 1.0, `penalty_rows`' two rows against the old
  body's hand-computed answer — rc 0.
- The same TU with `-D__CUDACC__` and empty `__host__`/`__device__` (the HD wiring's device pass) rc 0.
- `tools/check_hip_compat.py` passes. NOTE: it scans `src/`, `include/`, `tests/` — `engines/qfn` and
  `runtime/` are OUTSIDE its scan roots, so this is a tree-level check, not a check of the ported files
  (noted under Open questions).
- `engines/qfn` configures standalone rc 0 with the new include line (the CUDA targets themselves need the
  toolkit). `SAGUARO_QFN` is OFF by default, so the engine's sources are not compiled in this CPU build.
- No `PhiloxRound` or `SamplerParams` collision anywhere: `include/maya/kernels/sampler.hpp` is
  `maya::kernels`' own old-tree header (DS4's — see below), and `src/kernels/sampler_parity.cpp` /
  `src/metal/metal_sampler_test.cpp` keep their own structs.
- `sample_chain_test` and `sample_accept_test` re-pass after the `types.hpp` change.

## Step 3 — what DS4 / GLM / IK2 / HY4 / MM3 do differently (they switch in P7)

The reference (runtime + QFN): the #53 chain (`logit_bias -> penalties -> top_k -> top_p -> min_p ->
temperature -> pick`, ONE penalties stage first); the #9485 floor (NaN, <= 0, subnormal -> greedy, read
through one test); dense `logit_bias` row pointer added before the penalties; penalties over a per-launch
history buffer (`penalty_rows`); top_k capped at 64 (`kSelMax`, `sampler_kernel`'s KMAX); `min_keep`;
counter Philox keyed (seed, counter) with an optional Gumbel-max pick; a grammar/JSON mask hook; BOTH
exact acceptance methods (exact match + rejection with a q list, point mass when a row has none, the
bonus row inside the window).

| | DS4 | GLM | IK2 | HY4 | MM3 |
|---|---|---|---|---|---|
| home | `src/ds4/ds4_model.{hpp,cu}` + `src/kernels/cuda/sampler.cu` (`maya::kernels`) | `src/metal/sampler.{hpp,cpp}`, `spec.{hpp,cpp}` (`maya::metal`, Metal host) | `src/ik2/ik2_main.cu` + `src/ik2/metal/ik2_metal_spec.hpp` | `src/hy4/hy4_main.cpp` (host, on mm3's machinery) | `src/mm3/mm3_sample.hpp` + `mm3_main.cpp` |
| chain order | #53 (same kernel lineage as strata's) | #53 (host transcription) | top_k -> temperature INSIDE the exp -> top_p on the SCALED probabilities | MM3's order (temperature first; min_p/top_p one-pass) + a 40-nat window fast path | temperature FIRST, then top_k, then min_p and top_p COMPETING in one pass |
| #9485 floor | NO — NaN reaches the sampled branch with inv_t = 0 (a uniform draw over top-k: the bug strata's floor names); subnormal overflows 1/t | NO — NaN -> inv_t = NaN -> every cum NaN -> falls through to `ids[n_keep-1]` (the last survivor); subnormal -> inv_t = inf, same fallthrough | no floor constant found on its sampled path | NaN -> greedy (its test is `!(temperature > 0)`); NO subnormal floor (inv_t = 1.0f/T -> inf -> exp_neg clamps -> near-uniform over the window) | NaN -> greedy; NO subnormal floor |
| top_k cap | 64 | 64 | **1024** | via MM3 (no cap) | **none** (top_k > 64 keeps that many) |
| penalties | yes — STATEFUL (`set_penalties`; window = last `pen_n` <= 4096 of the state's tokens; per-verify-row history from flat state via `pen_rows(end0 + t)`) | yes — sorted-window counts; window = last `min(pen_n, 4096, hist)`; repeat multiply/divide shape as the reference | **none** | via MM3 (its `pen_n`; a NEGATIVE `pen_n` means the whole history) | yes — `pen_repeat > 0 && != 1` guard (<= 0 SKIPS the op; the reference multiplies); negative `pen_n` = whole history; counts over candidates + an `extra` list for penalised ids below them |
| logit bias | yes — sparse entries -> dense device row, LRU-4 cache, added before the penalties (same place) | yes — sparse (id, float) pairs, `s[id] += b` with NO bounds check | **none** | **none** | **none** |
| min_p | yes | yes (logit-space threshold + an explicit `max(n_keep, 1)`) | **none** | via MM3 (probability space `p[i] < min_p * p[0]`, one-pass with top_p) | yes (probability space, one-pass with top_p) |
| RNG / draw | Philox4x32-10, counter-based | Philox4x32-10, counter-based (exported `philox_uniform`) | **Gumbel-max always**: `argmax_i log p_i + gumbel_noise(salt, position, token)` — support-invariant like the runtime's gumbel option, but the only draw | `mt19937_64` STATEFUL per decode call/round, seeded `r.seed ?: 0x9E37...·counter`; plain path draws over a float polynomial-softmax window | `mt19937_64` STATEFUL; subtraction-walk draw (`u -= q; u <= 0`) |
| verify acceptance | exact match (greedy) + rejection with `SpecList` q lists (argmax drafts a point q=1; the drafter's own sampled drafts reuse their q list when the chain params match); **bonus = a SEPARATE `sample_row` launch at counter+n** (not a window row) | **exact match only** — "every row is picked exactly as plain decoding picks it - so the tokens are plain decoding's, only more of them per pass"; chained greedy NextN (MTP) drafts; `DraftLength` adaptive width | **exact match only** — greedy keeps the argmax agreements; a sampled request draws each window position by gumbel and keeps the draft where it IS that token ("the CUDA engine's way", `spec_step`) | **point-mass rejection only** — keep iff `u < p(x)`, else the skip-renormalised residual draw; NO q lists, no min(1, p/q) (the DSpark conf gates draft LENGTH, not acceptance) | rejection WITH q lists (`draw_residual`: max(0, p-q); **empty residual -> a fresh draw from p, which can emit the draft** — the reference's rule returns the draft as ACCEPTED) + point-mass skip draws |
| extras | logprobs per pick (top-k, after penalties, at T=1) + a forced token (think-budget end); batch/pipeline variants (`sample_multi`, `pipe_sample`, `verify_multi`); per-call params (t, tp, tk, mp, seed, counter as arguments) | `Sampling.greedy` a standalone bool DEFAULTING TRUE ("no sampler key: greedy"); single-row host `pick`; bias unbounded-checked | `SampleCfg = {temp, top_p, top_k, salt}`; adaptive dual-source `SpecCtl` (model drafter vs prompt lookup by measured times + per-depth acceptance, probing); its own chi-square sampling check (`ik2_main.cu:11463`) | adaptive `Extra` draft policy; Engram lookup drafts; vision; think_budget; the 40-nat window keeps < 1e-12 of the mass out | `Req` mixes chain params with request policy (max_new, think_budget, spec, conf, lookup, trust, turbo); candidate-driven `dist_c` over `Model::forward_cands` (kc largest + ties + penalised extras) |

What switching each engine would change (decisions for P7, not made here):

- **DS4**: the #9485 floor becomes live — NaN/subnormal temperatures move from garbage to greedy (a fix,
  but a seeded-output change on those inputs); the bonus token moves from a separate launch at counter+n
  into the window's last row (card-side parity owed); the penalty window's cap/shape (4096, flat state)
  maps onto the runtime's per-launch history; logprobs and the forced token stay engine-side wrappers
  (the runtime has no logprobs); its `sample_verify` maps onto `Sampler::Backend`'s `sample_tokens_spec`.
- **GLM**: `Sampling.greedy` defaults TRUE while the runtime derives greediness from the temperature —
  the switch must map the request semantics explicitly; NaN/subnormal behaviour changes (above); the
  sparse bias list becomes a dense row (and gains bounds); spec stays exact match (the runtime supports
  it: `accept_method` -> exact match for greedy); `DraftLength` stays engine-side; its host chain is a
  transcription of the SAME old-tree kernel the runtime transcribed — the arithmetic is the closest of
  the five, but the fallthrough-on-NaN difference is real.
- **IK2**: the biggest structural gap — no penalties, no bias, no min_p at all; top_k up to 1024 against
  the runtime's 64 cap (`sampled_k`/`kSelMax` — switching IK2 as-is would CHANGE its top_k behaviour
  above 64); temperature inside the exp with top_p cut on the SCALED probabilities (the #53 order is the
  opposite); gumbel-max keyed (salt, position, token) is NOT the runtime's `gumbel_exp(seed, counter,
  token)` — seeded output changes; exact-match verify maps cleanly; `SpecCtl` stays engine-side.
- **HY4**: inherits MM3's order (temperature before top_p's cut — switching moves the cut, observable at
  T != 1, which is the point of the order fixtures); the 40-nat window + float polynomial exp (~1e-7
  relative) becomes the runtime's exact chain (last-bit output shifts); mt19937_64 streams become counter
  Philox (ALL seeded output changes, and becomes position-resumable); point-mass verify can gain the q-list
  rejection; negative `pen_n` (whole history) must be decided against the runtime's clamp-to-0; NaN ->
  greedy already agrees; subnormal -> greedy is a fix.
- **MM3**: the order change above; the top_k cap 64 (requests with top_k > 64 change); mt19937 -> Philox
  counter (seeded output changes); the empty-residual fresh-draw becomes the reference's accept rule
  (an edge-path output change); the candidate-driven `dist_c` (forward_cands' kc largest + extras) becomes
  whole-row runs unless the engine keeps its candidate staging around the runtime's chain; `pen_repeat <=
  0` skipping becomes multiplying; negative `pen_n` decided as above.

## Step 4 — CPU tests + the compile checks

Run (the plan's modules only, one at a time, via ctest in `scratch/build-p8`):

- `sample_chain_test` — **Passed** (0.02 s; 1578 checks).
- `sample_accept_test` — **Passed** (1.44 s; 118331 checks).

Compile checks available on this host (no nvcc, no hipcc):

- Full CPU build: `cmake -S . -B scratch/build-p8 -G Ninja -DMAYA_BUILD_TESTS=ON` rc 0;
  `cmake --build scratch/build-p8` **232/232 rc 0** (every target, including the two new ones).
- The alias-layer syntax-check TU and its `-D__CUDACC__` empty-attribute device pass (step 2), rc 0.
- `tools/check_hip_compat.py .` passes — with the scan-scope caveat above.
- `engines/qfn` standalone configure rc 0.
- `git diff 8136ddd990..HEAD -- serve/qfn_engine.py engines/qfn/serve/server.py` — empty (0 lines).

### GPU owed to the manager

- The engine's full **CUDA** build (sampler.cu and every TU that includes the aliased `sampler.hpp`) and
  the full **HIP gfx906** build.
- On a card: `sampler_parity`, `verify_parity`, `spec_verify_parity`, `decode_cluster_parity` — the
  delegated twins now pin the device kernels against the library, so these are the bit-identity proof on
  hardware.
- QFN's greedy + seeded output against the device kernels (the host reference is pinned by the recording;
  the device kernels are source-unchanged and the alias is the same type — but the card-side confirmation
  is owed, DS4's `sample_verify` path included).
- Extending `tools/check_hip_compat.py`'s scan roots to `engines/qfn` + `runtime/` is worth doing when P7
  wires the engines onto `maya_sample` (noted, not done — outside this plan).

## Open questions

1. `kSelMax` = 64 is the reference engine's cap; IK2 drafts with top_k up to 1024 and MM3 has no cap.
   Raising it is a kernel change (the selection's round count); keeping it means P7's IK2/MM3 switches
   change behaviour above 64. Decide per engine at switch time.
2. Every non-QFN engine's seeded output changes when it switches (mt19937 streams, gumbel keyed
   differently, temperature-before-cut order) — each switch is a seeded-output-breaking change and must
   say so in its own plan; only DS4/GLM share the Philox lineage (and GLM's chain is the closest
   transcription of the reference).
3. The recorder's recipe is pinned to base `8136ddd990`'s twins; after P7 moves an engine onto the
   runtime, re-point the recipe at that engine's then-current mirror, or retire it once every engine
   samples through `runtime/sample`.
4. `verify_rows`'s greedy branch (argmax, no draw) is the runtime's reading of the engines' greedy
   verify paths; if a P7 engine drafts sampled tokens AND verifies greedily-routed windows, the
   `accept_method` tuning row (D-010) is where its band goes — the enum admits nothing lossy.

## Rules checked

No GPU, no engine build, no `nvidia-smi`; worktree containment (relative paths only — the one absolute
path is the sanctioned `/opt/llm/saguaro/.venv/bin/python` for `tools/check_hip_compat.py`); temp files
and build dirs under `scratch/` (gitignored); named-path commits, no `git add -A`; no `git stash`; no
sub-agents; the plan's test modules run one at a time; `serve/qfn_engine.py` +
`engines/qfn/serve/server.py` 0-line diffs from base; no test weakened (the recording and the engine's
twin are untouched except the documented delegation); this report force-added past the shared
`info/exclude` that names `REPORT-*.md` (line 28), the house way, the plan's "untracked" line
overridden by this plan's standing instruction — disclosed; no attribution lines.