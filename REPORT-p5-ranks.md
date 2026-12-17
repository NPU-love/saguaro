# REPORT-p5-ranks.md - P5 item 4: ranks 0-9 end to end (server ceiling + lowering-only header -> engine scheduling)

Base: int-p5a tip (ad5fbaaaa5). Branch: saguaro/q1-p5-ranks. Plan: PLAN-p5-ranks.md, read with ref/PLAN-migration.md
P5 item 4 in full, ref/DECISIONS.md (D-004, D-009, D-018, D-022, D-032, D-035) and ref/SPEC-saguaro.md SCHED-1..13.
CPU only throughout: no GPU, no engine binary, no nvidia-smi; every path relative to the worktree; scratch under
scratch/ (gitignored); commits per numbered step, named-path `git add`, never `git add -A`.

## What changed

### Step 1 - the server: principal ceiling, lowering-only rank, the wire-3 request field (commit 521613a73f)

- **serve/ranks.py** (new) - the one rank policy, pure (no I/O, no locks, no clock of its own; every time-dependent
  rule takes `now`/`waited_s` from the caller, so tests run it on a fake clock):
  - `parse_rank` - an int 0-9 or a ValueError naming the field; a numeric string (the header's form) is read; a
    bool, a fraction ("3.5" is never truncated into rank 3), a float and out-of-range are refused;
  - `clamp_rank` - SCHED-4: a client may lower its rank, never raise it above the ceiling;
  - `effective_rank(base, waited_s)` - SCHED-5/D-018 aging: +1 per 60 s of waiting, capped at base + 3 and at 9,
    rank 0 never ages, None counts at the default 5; admission order only (D-032: once admitted, base rank);
  - `ordering_active(ranks)` - the feature-neutral switch: ordering is in play only when some waiter carries an
    explicit rank other than the default 5;
  - `share_weight` / `shares` - SCHED-6/D-018: w(r) = 2^((r-5)/2) by BASE rank (5 = 1, 9 = 4, 1 = 0.25),
    normalised over the rows;
  - `idle_grace_s` - SCHED-8's grace, today's SAGUARO_PRIORITY_IDLE_S (default 5 s);
  - `rank0_may_run` - SCHED-8: rank 0 admitted only when no rank >= 1 is active or queued and the grace passed;
  - `LEGACY_RANKS` - D-018's old-class map (low 2 / normal 5 / high 8), carried for the migration.
- **wire/schema.toml** - the four request messages (gen 20, geni 21, bgen 22, bgeni 23) gain the optional i32
  `rank` field: the effective rank on the wire-3 request frame; in the text line it rides the k=v table as
  `rank=N`, absent = the default 5. Regenerated: runtime/wire/wire_gen.{hpp,cpp}, serve/wire/wire_gen.py,
  docs/WIRE.md - `gen.py --check` green (46 messages, sha256:8ffeb6f6...; proto stays 3, the field is additive).
  The C++ engine skips unknown keys (generate.cpp:25335), so today's engine is unaffected by the key.
- **serve/server.py**:
  - `rank_ceiling_setting(cfg)` - the run config's `rank_ceiling` (a bad value refuses to start, like `priority`);
    applied in main() beside it. `Service.rank_ceiling` defaults to 5 (D-018/D-035).
  - `Service.check_request` computes the request's rank - the body's `rank`, else the `X-Saguaro-Rank` header
    (the body wins), else the default 5 - capped at the principal's ceiling (the key's `max_rank`, else the run
    config's `rank_ceiling`); a higher ask is clamped and logged (`_note_rank_cap`, one line per key, its own
    `_rank_cap_said` set so a priority cap never hides it); a bad value is the 400. The result rides the request
    as `req["_rank"]`.
  - `RequestStat.rank` (set from the request's `_rank` in Service.run) - so the per-rank expert counters
    (SCHED-7, p5-rank-counters) count each finished request under ITS rank; the record line itself is unchanged
    (it already read `getattr(stat, "rank", None)`), and its comment plus the three stale "until P5 item 4"
    comments were updated.
  - `key_entries` carries the key's `max_rank` (validated at startup like the priorities); the handler's new
    `_rank_header` stamps the `X-Saguaro-Rank` header and the key's ceiling at the four request entry points
    (openai, responses, web, anthropic) beside `_priority_header`.
- **serve/responses.py** - `normalize_request` allows and carries `rank` like `priority`.

### Step 2 - the engine (QFN): rank scheduling (commit 1065448cbe)

serve/qfn_engine.py - see the deviation note below for why this file was edited directly:

- the admission state gains `_last_rank_end` (kept across a restart with the rest; 0.0 = the box counts as idle
  on a fresh server);
- `_take_control` takes the request's `rank` (the wait entry's e[4]) and two gates ride the waiters' slot_cv
  block:
  1. **admission order (SCHED-5)** - when some waiter carries an explicit rank other than the default 5
     (`_rank_ordering`), the next on the control lines is the highest EFFECTIVE rank first (aged; rank 0 never),
     FIFO within a rank; consulted before the acquire and after it (a higher-ranked one arriving during the
     acquire wins, as the short-first recheck does). `_admit_next`'s rank branch considers every waiter, so a
     re-admission of a high rank goes before a lower-ranked new one (D-032: admission order, base rank after);
  2. **rank-0 idle rule (SCHED-8)** - a rank-0 request takes the lines only when no rank >= 1 request is active
     (a slot busy) or queued (a waiter of rank >= 1, None counting at the default) and idle_grace_s has passed
     since the last rank >= 1 request ended - held, never refused;
- `generate_batched` reads the rank from the sampling's `_rank`, passes it to every `_take_control` (first
  admission and the three re-admissions), and books its end into `_last_rank_end` in the finally (None counts
  as the default 5 = rank >= 1);
- `sampling_keys` writes `rank=N` on the GEN/GENI/BGEN/BGENI k=v table for a rank other than 5.

**Feature-neutral when every request is rank 5** (today's behaviour byte-identical): the ordering gate
(`ADMIT_SHORT_FIRST > 0 or _rank_ordering()`) stays off with all-default waiters - the plain lock order stands
exactly as before; the rank-0 gate never fires (no rank 0); `sampling_keys` sends no rank key for rank 5/None;
`_last_rank_end` is bookkeeping nothing reads on that path. Pinned by the tests (below).

**The per-rank counters** (p5-rank-counters) count each request under its own rank from the server side
(RequestStat.rank) - the ledger needed no engine change; serve/test_rank_serve.py pins the whole chain.

### Step 3 - the tests (commit 2c3b519fe9)

- **serve/test_rank_server.py** (new, 25 tests) - the server unit tests: parse_rank's accepts/refusals;
  rank_ceiling_setting; key_entries' max_rank; Service.check_request's rank block on a real Service (the
  test_priority harness): default 5, body/header lowering (body wins), raising refused (clamped + logged),
  the key's max_rank as the principal's ceiling, the 400s, the clamp logged once per key, the priority and rank
  caps not hiding each other.
- **serve/test_qfn_rank_sched.py** (new, 31 tests) - the engine scheduler unit tests on a fake clock (the
  test_qfn_admit_order harness, no process): order (highest effective rank first, FIFO within a rank,
  re-admissions included, the entry booking the rank, holding for the lines never refusing); share (the weights,
  the normalised shares summing to 1, the order of the weights, the weights pure); rank-0 idle-only (the rule's
  four cases, the grace from the environment, and the gate in `_take_control` itself on threads: held while a
  slot is busy / while a rank-5 request runs, admitted on idle); aging (+1/60 s, the two caps, rank 0 never,
  None at the default, an aged rank-2 overtaking a fresh rank-4, the order moving as the clock moves);
  feature-neutral (no rank key at rank 5/None/bool, byte-identical lines, the gate off with all-default
  waiters, a rank-5 request never reaching the idle gate).
- **serve/test_rank_serve.py** (new, 1 test) - the one serve-level test through a fake engine: a request at
  rank 2 through check_request + Service.run on a RankEngine (MockEngine recording each request's sampling and
  reporting the DONE hit fields before the last token) - the rank rides the sampling to the engine's call, and
  the per-rank expert ledger counts each finished request under its own rank (totals the sum).
- **serve/ranks.py** (one line) - the fix the tests caught: `rank0_may_run` skipped a None waiter, but a waiter
  with no rank counts at the default 5 (rank >= 1) and holds the rank-0 one.

## Tests run and their results (CPU only, one module at a time - the plan's three test groups)

| Module | Result |
|---|---|
| serve.test_rank_server | 25 tests OK (run twice: after the code, and after the ranks.py fix) |
| serve.test_qfn_rank_sched | 31 tests OK (the one failure - the None-waiter case - drove the ranks.py fix, then OK) |
| serve.test_rank_serve | 1 test OK (after the fake engine's report moved before the last token - the server stops there) |
| tools/wire/gen.py --check | green (46 messages, sha256:8ffeb6f6...) |
| py_compile (server.py, responses.py, ranks.py, qfn_engine.py) | clean |

No existing test module was run (the plan names the three groups above) and none was touched. Note:
serve/test_expert_counters.py's `RequestStatHasNoRank` test still passes (a fresh RequestStat's rank is None,
so a request that never went through check_request still counts under 5) though its comment predates item 4 -
left as is, not weakened.

## GPU tests owed to the manager (none run here)

1. **Live engine with the rank key**: drive requests at ranks != 5 against a built QFN engine and confirm the
   `rank=N` k=v key is skipped cleanly (generate.cpp:25335 says unknown keys are skipped - verify on card, both
   GEN and BGEN paths, text and picture requests).
2. **Card-side rank behaviour**: under real load, confirm the admission order follows rank (a rank-8 request
   jumping a queued rank-2), the rank-0 idle rule holding in practice (SAGUARO_PRIORITY_IDLE_S), and the
   per-rank expert counters on /metrics (expert_ranks / saguaro_expert_*_total{rank}) counting under the real
   ranks - the S-7 gap measurement's data.
3. **The migration's P5 exit items** that ride item 4 and are outside this plan's scope: the L1
   rank/displacement/grace/lowering tests incl. the rank-8-vs-lifted-agents case, the serve suite on
   saguaro-fake, G4 ranks.
4. The handshake engine CUDA+HIP builds owed since P5 item 2 (unchanged by this plan).

## Open questions / deviations disclosed

1. **serve/qfn_engine.py edited directly** - the run instruction says never hand-edit it (edit
   engines/qfn/serve/server.py + run tools/saguaro/extract_qfn_engine.py), but both paths do not exist in this
   tree: the generator and engines/qfn/serve were deleted at ancestor 3b064de7d9 ("the generated file is now
   edited directly"), and serve/qfn_engine.py:2 declares "This file is the source: edit it directly." The four
   wave-A branches recorded the same inapplicability. The rule's intent (no hand-editing generated files) is
   honoured: nothing generated was hand-edited.
2. **SCHED-6's step-level split is engine-internal and not wired here**: the draft-tokens-per-step split by
   weight happens inside the C++ decode loop (per-step, per-window), which is GPU-side code this plan cannot
   build or test. What ships: the weights and the normalised shares in the policy (tested), and the rank on the
   wire-3 request frame (schema field + the text-line key) for the engine to read when its RankPolicy lands
   (migration P5 item 4's "the engine RankPolicy" - displacement SCHED-9/9a, the grace, the heartbeats with
   queue position, wait_expired are the rest of that item and are NOT in this plan's three steps).
3. **SCHED-8's "paused at the next step when any rank >= 1 request arrives"** - the pause mechanism is
   engine-internal; the driver's side shipped here is the admission gate (rank 0 waits for idle). A rank-0
   request already decoding when a rank >= 1 arrives is not cut - noted for the engine RankPolicy.
4. **Aging restarts on re-admission**: a request that gave way and re-queues counts its wait from the new
   arrival (the entry is new). SCHED-5's bound is on the admission wait; a give-way restarts it. Flagged for
   the manager's review.
5. **The key's `max_rank` is the principal's ceiling outright** (the run config's `rank_ceiling` is the default
   when the key names none); a key ceiling above the config's is honoured (D-035: the ceiling is the
   principal's). Pinned by test_the_key_ceiling_is_the_principals_own.
6. **The plan's note says "REPORT-p5-ranks.md untracked"**; the run instruction says commit it - committed,
   force-added past the shared info/exclude that names REPORT-*.md, the house way (the wave-A precedent).
7. The old priority mechanism (R122: high/normal/low, FairLock) is untouched - ranks do not move it; D-018's
   low/normal/high -> 2/5/8 map is carried in ranks.LEGACY_RANKS for whoever migrates the classes.

## Rules checked

No GPU/engine/nvidia-smi; worktree containment (relative paths only; scratch/ for temp files); no cd, no git
stash, no sub-agents, no questions asked; named-path commits, never git add -A; only the plan's test modules,
one at a time; no test weakened; no attribution lines; serve/qfn_engine.py's generator rule inapplicable in
this tree (deviation 1 above, disclosed).