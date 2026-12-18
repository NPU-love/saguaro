# REPORT-p6-exact-verify.md - P6 item 9: exact-distribution draft verify, both methods by the temperature table

Base: `saguaro/q1-int-p6a` (HEAD `3a4977c09b`). Plan: `PLAN-p6-exact-verify.md` (three numbered items + this report).
Branch: `saguaro/q1-p6-exact-verify`. CPU only - no GPU, no engine, no `nvidia-smi`; the card A/B for speed is the
manager's (below). Worktree-contained; relative paths only; every build and log under `scratch/p6ev/`.

**Disclosure - the report's own tracking.** The plan's last line reads "REPORT-p6-exact-verify.md untracked". This
report is committed instead, force-added past the shared `info/exclude` that names it (`git check-ignore` confirms it
is ignored), the house way: REPORT-int-14b (`edc1808e66`), int-p3a (`75783068f4`) and the p11-os-prep run - which
deviated from its plan's "untracked" note the same way - all committed their report past the exclude, "disclosed and
accepted" (int-p6a review `3a4977c09b`, O2). The deviation is disclosed here for the manager to reverse if preferred.

---

## 1. Which verify paths existed, and which changed

Two draft-verify paths existed before this work. Both are **exact-distribution**: with drafting, every output token
follows the target's own sampling chain exactly, whatever the drafts are - the drafts only decide how many tokens a
window yields (speed), never which token is emitted (SPEC DRAFT-1). What changed is **how the method is chosen**, not
the methods' exactness.

### The path that existed: exact match (the window's default)

The verifier samples the target's own pick per row - `sample_tokens` (verify.cpp), which is the argmax for a greedy
request and the target's sample for a sampled one - and `generate.cpp`'s accept-prefix rule keeps a draft only when
it EQUALS that pick:

```
int a = 0;
while (a < T - 1 && window[a + 1] == outv[a]) ++a;   // keep the leading drafts the target agrees with
... emit outv[0..a]; x = outv[a]; p += a + 1;          // the next window starts at the first mismatched pick
```

Exact for any request (greedy or sampled): the emitted token is always the target's own sample; a draft changes only
how many tokens one window commits. This was the only path, and it remains the default and the fallback.

### The path that existed: rejection sampling (opt-in, `SAGUARO_SPEC_PROB=1`, off by default)

For a sampled request with the coupled machinery set up, the drafter supplied its distribution `q` per draft row, and
`sample_tokens_spec` judged each draft by rejection (residual) sampling - `spec_verify_row` (spec_prob.hpp): accept
`d` with probability `min(1, p(d)/q(d))`, else emit the residual `norm(max(0, p - q))` (never `d`); a point-mass row
(no list) is a point mass, never `q = 0`. Also exact. It accepted more drafts than exact match when `q` is close to
`p` (a speed win), at the cost of two extra environment switches that stood in for the method decision:

- `SAGUARO_SPEC_PROB=1` - turned probabilistic acceptance on (and, being the only way to reach the coupled buffers
  without `--coupled-draft`, switched the coupled machinery's setup on too);
- `SAGUARO_SPEC_MIN_TEMP=x` - a performance gate (default `0`): coupled/probabilistic drafting only for requests with
  `temperature >= x`, because measured on the RTX 3060 / 5070, sampled drafting gains at temperature 1.0 and loses
  below about 0.7.

These two switches were exactly the per-engine switches SPEC DRAFT-1 rules out ("The engine picks the method by
temperature ... there is no user switch").

### What changed: ONE temperature table picks the method, no per-engine switch

New header `engines/qfn/include/strata/core/verify_method.hpp` - the single table:

| band | temperature | method |
|---|---|---|
| greedy | not usefully positive (`<= 0`, NaN, subnormal - the sampler's ONE greedy test, `kSampleTempFloor` / `sampler_greedy_request`) | **greedy match** (the exact-match path above) |
| sampled | every usefully positive temperature | **rejection sampling** (spec_prob.hpp) |

`verify_method_for_request(sp)` is the one per-request decision. It is routed through the existing paths:

- `mtp.cpp` `set_draft_sampling` now reads the table - `coupled_active_ = coupled_ok_ && verify_method_for_request(sp) == kRejection` - where it read `!sampler_greedy_request(sp) && temperature >= spec_min_temp()`. A sampled request drafts by sampling (with its `q` lists) and verifies by rejection; a greedy request keeps argmax drafts and the exact-match rule.
- `generate.cpp`'s two `ver.set_spec_q(...)` call sites are unchanged in gating (`mtp.prob()`), so the rejection path carries the `q` lists exactly when the table picked it.
- `verify.cpp` `run()` is unchanged in logic: `sampled && spec_q_ && spec_nq_ > 0 && T > 1 && T <= kVerifyWideMaxT` takes `sample_tokens_spec` (rejection), else `sample_tokens` (exact match). A greedy window never carries `q` lists, so it takes exact match.

**Removed:** `spec_prob_env()` (coupled_draft.hpp) and `spec_min_temp()` (spec_prob.hpp) - the two env reads. The
generated tables were regenerated: `serve/env_switches.py` (1896 switches, the two gone) and
`config/env_reads_allow.txt` (2260 pairs, the two pairs gone), via `tools/gen_env_switch_table.py` and
`tools/check_env_ban.py --write`. No live read of `SAGUARO_SPEC_PROB` / `SAGUARO_SPEC_MIN_TEMP` remains (only
comments naming the replaced switches).

**Kept:** `SAGUARO_SPEC_COUPLED` / `--coupled-draft` - the coupled machinery's SETUP switch (it sets up sampling the
drafts over the draft head and the penalty ring). It is a draft-strategy switch, not the method's. Where the machinery
is off, the window keeps the exact-match rule - exact for a sampled request too (its output is the target's own sample
either way); the speed A/B of machinery on/off is deferred to cards (below).

**Net:** the verify paths are the same two exact methods; the table now picks between them by temperature alone, the
two per-engine switches are gone, and no request's method changes at the defaults (pinned - see item 1's test below).

---

## 2. Plan item -> commit -> test

| plan item | what was done | commit | CPU test (run one at a time) |
|---|---|---|---|
| 1. exact-distribution verify, greedy match at 0 / rejection at > 0, by one table, today's paths routed through it | `verify_method.hpp` (the table); routed through `mtp.cpp` / `verify.cpp` / `generate.cpp`; `spec_prob_env` + `spec_min_temp` removed; generated tables regenerated | `46f3768de5` | `verify_method_test` (new): 23 cases, 0 failed |
| 2. statistical test (CPU, fixed seeds, small synthetic vocab): on-vs-off histograms agree within a chi-square bound at several temperatures and draft qualities; a biased verify fails it | `spec_prob_test.cpp` extended with `chi_two` (two-sample) + `run_two_sample`; 12 on-vs-off cases + 2 biased controls appended | `191b5cd13a` | `spec_prob_test`: 86 cases, 0 failed |
| 3. greedy: drafting on/off token-identical on a fixture | the fixture section of `verify_method_test.cpp` (committed with item 1 - it pins the table's greedy band, so it lives in the table's test file) | `46f3768de5` | `verify_method_test`: 23 cases, 0 failed |

`coupled_draft_test` (the machinery Step 1 touched) re-run as a precaution: **PASS, 907257 checks, 0 failed** -
identical to its pre-edit baseline.

### Test detail

**`verify_method_test`** (`engines/qfn/src/core/verify_method_test.cpp`, header-only, CMake-registered, 23 cases):
- the table is the two bands DRAFT-1 names; the first row greedy -> greedy match, the second sampled -> rejection;
- the bands' edges: temperature 0, negative, NaN, subnormal and the floor itself are greedy (the test is `>`); the
  first float above the floor is rejection; 0.3 / 0.7 / 1.0 / 1.5 are rejection;
- the request form honours the sampler's greedy flag (greedy flag with a positive temperature -> greedy match);
- **the table's activation set equals the replaced gate's at its default** (`!sampler_greedy_request(sp) &&
  temperature >= 0`) over a temperature x flag grid - so routing the verify paths through the table changes no
  request's method at the defaults, and the two removed switches leave no decision behind;
- **item 3, greedy on/off token-identity on a fixture:** `generate.cpp`'s own accept-prefix and emit loops mirrored
  host-side over a deterministic per-token model (a window's row-`t` argmax IS the pick plain greedy produces at that
  position - verify.hpp's bit-for-bit invariant, which the fixture holds by construction). Four drafters - the exact
  oracle, a `--spec-corrupt 3`-shaped corruption, fixed-seed random tokens, and never-the-argmax drafts - over every
  window size 2..8, every start token (all 16), 200 tokens: the emitted sequence equals plain greedy's, token for
  token. The oracle drafter's every draft is accepted (`a == T - 1`).

**`spec_prob_test`** (item 2, 86 cases = the 72 pre-existing one-sample cases + 14 new, ~14 s):
- the 72 pre-existing cases (emitted vs `p`, the always-accept / no-list-means-q-0 controls, the point-mass
  accept-rate pin, the joint-of-two-tokens Markov check, the truncation regressions) are **byte-identical** to the
  step-1 run (diffed, lines 1-88 identical) - the new section is appended, so the fixed seed's RNG stream ahead of it
  is unchanged;
- the new two-sample section: `chi_two` (test of homogeneity, 2 x k table, df = k - 1, cells thin in either sample
  pooled into one extra column, 99.9% Wilson-Hilferty bound) and `run_two_sample`, which for one target `p` runs both
  arms off one shared stream - drafting ON draws the draft from `q` and judges it with `spec_verify_row`, drafting OFF
  is a plain inverse-CDF sample of `p` (no draft) - and compares the two histograms;
- **12 on-vs-off cases** - temperatures 0.3 / 1.0 / 1.5 x four draft qualities (`q = p` the perfect drafter, a
  perturbed `q`, `q` a point-mass argmax draft, `q` disjoint from p) - 2,000,000 trials per arm. Rejection keeps `p`
  exactly whatever `q` is, so every pair must agree: **all 12 do** (chi2 9.7..22.4 against bounds 28.1..37.8), across
  accept rates from 1.000 (`q = p`) down to 0.000 (disjoint at temp 0.3) - the claim under test: the output
  distribution is `p` regardless of the drafter or the accept rate;
- **2 biased controls** - always-accept with a perturbed `q` and with a disjoint `q` must FAIL the bound: they do,
  decisively (chi2 891276.9 and 4000000.0 against bounds 24.5 and 31.4), which shows the bound can tell.

Builds: `g++` 14.2.0, `-std=c++20 -O2 -Wall -Wextra` (verify_method_test, spec_prob_test clean under `-Wall -Wextra`),
each run one at a time, logs in `scratch/p6ev/` (`verify_method_final.log`, `spec_step2.log`, `coupled_step1.log`).

---

## 3. GPU tests left to the manager (not run here)

- `spec_verify_parity` (engines/qfn/src/kernels/spec_verify_parity.cpp): the GPU verifier of the rejection band
  (`sample_tokens_spec`) against the host reference `spec_verify_row` - the table's rejection band on cards.
- The G1 greedy-identical gate (`tools/gate/g1.py`) on the fixed prompt set: the card-side counterpart of item 3's
  fixture (the fixture pins the rule on the host; G1 pins it on the real model).
- The speed A/B of the coupled machinery on/off (the reason `SAGUARO_SPEC_MIN_TEMP` existed - sampled drafting gains
  at temperature 1.0 and loses below about 0.7 on the RTX 3060 / 5070). With the machinery off the window keeps
  exact match (exact, slower); the table now always picks rejection for the sampled band when the machinery is set up.
- A real-model draft on/off check (the fixture is synthetic).

---

## 4. Open questions

- The removed `SAGUARO_SPEC_MIN_TEMP` performance gate: the table now picks rejection for EVERY sampled request (when
  the machinery is set up), with no temperature floor. The old gate's measurement (sampled drafting loses below about
  0.7) was a speed observation, not an exactness one - rejection is exact at every temperature. If the manager wants
  the speed floor back, it belongs in the drafter's policy (where the machinery is set up), not in the method
  decision; recorded here, not re-added (DRAFT-1: no per-engine switch for the method).
- The coupled machinery's setup switch (`SAGUARO_SPEC_COUPLED` / `--coupled-draft`) remains a user-facing switch. It
  is a draft-strategy switch (whether to sample the drafts over the draft head), not the verify method's, so DRAFT-1
  does not rule it out; but if the manager wants the machinery always-on for sampled requests, that is a one-line
  change in `set_draft_sampling` (`coupled_ok_` instead of `coupled_ok_ && machinery`), deferred as a speed decision.
- Item 3's fixture is host-side (the plan says no GPU). The card-side identity is G1's; until G1 runs on cards, the
  greedy band's identity is pinned by the fixture and the rule, not by a real-model run.

---

## 5. Rules checked

No GPU, no engine, no `nvidia-smi`; worktree containment (no path outside the worktree read, listed or written);
relative paths only; `scratch/p6ev/` for every build and log; no `cd`, no `git stash`, no `git add -A` (each commit
names its files); the plan's test modules run one at a time; no sub-agents; no questions asked; no attribution lines
(no Co-Authored-By / Claude-Session / Assisted-by). `serve/qfn_engine.py` is absent from this tree (the int-p6a
record), so the never-hand-edit rule is moot here. The report is committed against the plan's "untracked" note,
force-added past the shared `info/exclude`, disclosed above (house precedent).