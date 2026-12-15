# REPORT-ds4-prefetch-recent — DS4.1 Flash: the recent-pick prefetch signal (PLAN-ds4-prefetch-recent.md, brief 1 of REPORT-ds4-qfn-ideas.md)

IMPLEMENTATION of the plan's brief 1 (the study's rank #1): DS4's decode expert guesses get QFN's second signal -
the conversation's own recent picks, newest first - ahead of the router-gate guesses, behind
`SAGUARO_DS4_PREFETCH_RECENT` (0 / unset = today's gate-only guess; N = how many recent picks per layer to keep,
e.g. 8). Off-card run: no GPU, no engine, no `nvidia-smi`; the two changed CUDA translation units were compiled
(nvcc, code generation only) and the plan's CPU test module was extended and run. Commits: `f3c8efa70b` (step 1,
the bookkeeping + its test), `b2deb1ecc4` (step 2, the wiring), this report to follow.

## 1. What changed

### 1.1 The bookkeeping, ported from QFN (new `src/ds4/ds4_prefetch_recent.hpp`, step 1)

Host-only (no CUDA), mirroring `engines/qfn/src/core/qfn_prefetch.cpp`'s `record` / `list_locked` as the plan
requires. The QFN code quoted (the plan: "QFN is the reference: quote the QFN code you port"):

- the signal itself, `qfn_prefetch.cpp:39-41`: *"the conversation's own recent picks, newest first (the strongest
  signal: DS4's guesses are wrong by a whole window too, and so is any heat ranking, but a pick one token old is
  this conversation's expert), then the profile's heat for what has not been routed lately"*;
- the stamp convention, `qfn_prefetch.cpp:29`: `const uint64_t stamp = win + 1;   // 0 means "this pair was never
  routed"` - kept as-is (`RecentPicks::record`);
- the list shape, `list_locked` (`qfn_prefetch.cpp:45-68`): recents newest-first (a future stamp is recent too;
  ties by index, deterministic), each list capped at `rank`, the heat appended deduped up to `2 * rank` - kept as
  `prefetch_candidates` (recents capped at the ring's `keep`, heat behind, deduped, at most `2 * keep`).

`RecentPicks` keeps each layer's most recent `keep` picks in a ring - an expert distinct, a re-pick moving it to
the front with the new stamp, the ring keeping the last `keep` (the plan's "the last W picks per layer, newest
first") - stamped with the window that picked it (the request's seq + 1). No mutex: the service thread is the only
reader and writer (record at each request's picks, list at the next layers' guesses); QFN's mutex is for its
multi-threaded dispatch (`qfn_prefetch.hpp:25-27`). `last()` exposes a (layer, expert)'s stamp (the test pins it).

### 1.2 The wiring (`src/ds4/ds4_model.cu`, step 2)

- **The switch** (next to `DS4_AHEAD`'s reads, ~`:2276`): `SAGUARO_DS4_PREFETCH_RECENT` via `saguaro_env` (the
  `DS4_PREFETCH` naming; the `env_count`/`getenv` shape of `ds4_main.cpp:5238`'s block: `atoi`, clamped - `1..64`,
  0 / unset / garbage = off). `pf_recent > 0` with neither `DS4_AHEAD` nor `DS4_PREFETCH` on: turned off at load
  with a stderr line (no guesses to lead); otherwise the setting is logged at start (the `DS4_PREFETCH` shape).
- **Record** (`serve_lane`, before `ahead_ask` / `xp_ask`, ~`:19162`): each request's routed picks
  (`r.ids[t][i]`, `i < l.k_exp`, in range) go into the layer's ring stamped with the request's seq (`next`) - as
  QFN's `record` goes before its `ask` (`expert_source.cpp:5760-5778`). Every request the service thread answers
  (decode tokens, verify windows, the drafter's blocks) records; the prompt path publishes no mailbox request, so
  it records nothing - the signal is decode's, as QFN's is (its record reads the verify windows' ids).
- **The guess order** - `ahead_ask` (~`:15368`, the page-cache prefetches and the RAM store's guesses) and
  `xp_ask` (~`:15521`, `DS4_PREFETCH`'s ring copies): before the device's gate guesses, a recent pass lists the
  layer's candidates (`pf_heat`'s heat + `pf_rec`'s recents through `prefetch_candidates`) and hands them through
  the SAME filters as the gate's (`file_read` / `store_ahead` / EP's `ep_swappable` / ring-held / RAM / slot), so
  the prefetch queue, the store's guess queue and the ring's copy queue take recents first. The recents ride
  `ahead_fl`'s bit 32 (and the asked-for bit 8, so `DS4_AHEAD_ORDER` computes them first and `DISK_SKIP_AUTO`'s
  cold bit 16 applies) - but no rank and no gate hit bits (1/2/4): the lookahead's hit statistics stay the gate's
  alone, and the signal's own recall counts separately (`st.pf_recent` handed / `st.pf_recent_hit` picked at the
  layers they led, `ds4_model.hpp`'s Stats; `ds4_main.cpp`'s end-of-run line "recent-pick guesses: ...").
  `xp_ask`'s gate loop keeps its exact behaviour (the `m <= 0` check only moved below the recent pass - both a
  `continue`), and the recents there are capped by the same `xp_max` as the gate's.
- **`pf_heat`** (~`:15341`): the layer's heat fallback - the profile's hottest of it (top `pf_recent` by routed
  count, the lower expert first among equals), `prof` standing in for QFN's `--expert-profile` file (DS4's own
  runtime routed-expert profile, the same `prof` the lookahead's hit counts read).
- **The ring's index**: one ring per layer of `L`, sized at load where `ahead_fl` is (`pf_rec.init`, ~`:6066`).

### 1.3 The store (`src/ds4/ds4_store.hpp`, step 2 - comment only, and why)

The plan: *"feed it the recent-pick-ordered guess list so a guessed read that becomes demand is dropped/re-ordered
correctly."* The feeding is `ahead_ask`'s recent pass calling `store->guess(j, e)` in candidate order (the store's
guess queue is FIFO in call order); the store itself needs no change - its rules already handle any guess order:
a guessed read asked for is promoted ahead of the other guesses (`promote`, `ds4_store.hpp:681-696`), and a guess
still queued once the token is past its layer is dropped unread (`cancel_stale`, `:386-419`; one being read
finishes). Both are pinned note by note for the recent order by step 1's `test_prefetch_recent_queue`. The queue's
header comment (`:21-24`) now names the order the guesses arrive in.

### 1.4 Docs and the generated switch table

- `docs/SETTINGS.md`: the switch's row (next to the DS4 decode service rows), placement-class stated, the card A/B
  named as what decides it.
- `serve/env_switches.py`: regenerated (`tools/gen_env_switch_table.py`; the scan takes the new
  `saguaro_env("DS4_PREFETCH_RECENT")` read; `--check` rc 0; the one added name). `tools/test_repeatable_switches.py`
  scans `engines/qfn/src` only - no classification owed for a `src/ds4` switch (its own docstring's scope).
- `CHANGELOG.md`: owed at merge, with the measured numbers once the card A/B is in (the house pattern: one
  measured-claims-only bullet per merged item; none yet).

### 1.5 Exactness

Rounding (placement) class, not exact - the brief says so and the code agrees: no routing change, the same experts
are computed, only fetched / staged earlier or on another lane (the GPU ring computing a guessed expert instead of
the CPU lane changes the sum order - the DS4 placement effect `DS4_PREFETCH` already ships at: decode KL 0.0082 vs
the 0.0074 floor, `ref/REPORT-ds4-qfn-ideas.md:85-88` quoting the ledger). Off by default; judge with the DS4
placement reference (a placement-change reference build), per the ledger's evict3 note (the ledger itself,
`ref/PERF-LEDGER.md`, is not in this tree - see open question 4).

## 2. Tests run and their results (CPU-only; the plan names one module)

`tests/ds4_store_test.cpp` (the plan's: *"extend tests/ds4_store_test.cpp ... with a recent-pick ordering case"*),
run one at a time, per the run rule:

- **`test_prefetch_recent_book`** (new): the ring - cold start guesses nothing; out-of-range picks skipped; a
  re-pick moves to the front; the ring keeps the last `keep` (the oldest dropped); the stamp (`win + 1`, `last()`);
  layers isolated; the merge's order (recents newest-first, then heat, deduped, at most `2 * keep`); the switch off
  records and hands nothing.
- **`test_prefetch_recent_queue`** (new, the plan's ordering case): guesses fed in the recent-pick order (recents
  5, 3 then the gate's 6, 7) through the store's queue - a guessed read that becomes demand (3) is promoted ahead
  of the other guesses (the read order pinned note by note: 5's held first read, 3's three, the demand 4's three,
  5's other two), 6's and 7's (never asked for, token past their layer) are dropped unread, `held` counts exactly
  the three.
- **Build + run** (the file's own documented build): `g++ -std=c++17 -O2 -Wall -Wextra -pthread -I src/ds4
  tests/ds4_store_test.cpp` - zero warnings; run in `scratch/ds4-prefetch-recent/`: **ALL OK, rc 0** (O_DIRECT
  opened and the refused-read fallback exercised too). Re-run after step 2's wiring: **ALL OK, rc 0**. The ctest
  target (`CMakeLists.txt:2674-2678`) needs no change (same file, already registered).

Compile checks of the changed GPU code (nvcc 13.1, code generation only - nothing run on a card):

- `src/ds4/ds4_model.cu` and `src/ds4/ds4_main.cpp` (the two translation units the change touches; the only ones
  including the changed `ds4_model.hpp`): `nvcc -std=c++20 -arch=sm_75 -DMAYA_VERSION -I include -I src/ds4 -I
  third_party/ggml -c` - **rc 0, zero errors**; with `-Wall -Wextra`: ds4_main.cpp **zero warnings**; ds4_model.cu
  the 12 pre-existing ones only (unused parameters at `:7292/:14081/:14096/:21967`, sign-compare and format at
  `:23216/:25957-26106` - all on lines the change never touched).
- `tools/gen_env_switch_table.py --check`: **rc 0**.

Not run: any other test module (the plan names none), any GPU test, the engine, the full `maya-ds4` build (below).

## 3. GPU builds and card tests owed to the manager

**Builds owed:** the full `maya-ds4` build + link from scratch (this box has nvcc 13.1 but no GPU and the build's
ggml path fetches llama.cpp unless `MAYA_GGML_DIR` is set; the changed translation units were compile-checked
instead - section 2 - and the change adds no new link-time symbol: the header is inline-only, the rest in-TU).

**Card tests owed** (the plan's and the task's, combined; 4x T4 EP config):

1. The `DS4_PREFETCH` gate shape (bench/ds4-pf2, 4 loads/arm - the bench is the manager's card-box tooling, not in
   this tree) crossed with `SAGUARO_DS4_PREFETCH_RECENT` off / on (8; sweep 4/8/16 if it pays): **solo / n2 / 57K
   read / beside**, decode tok/s and the reads' indirect effect (the store's guess queue warms sooner).
2. **1 / 2 / 4 chats decode + 32K read, greedy byte-compare vs off** (the task's card load): placement class, so
   near-tie flips are expected where they are - the greedy compare is the gate; where the text differs, the decode
   KL vs a **placement-change reference build** (the ledger's evict3 note; the bars: DS4_PREFETCH's own 0.0082 vs
   the 0.0074 floor, `ref/REPORT-ds4-qfn-ideas.md:85-88,282-286`) is the judge, not exactness.
3. **EP on and off** (the ref report's open question 4: the ring should not assume EP-off; the xp_ask recent pass
   carries the same `ep_swappable` filter as the gate's).
4. What to read off the engine log: the start line (`DS4_PREFETCH_RECENT=N: ...`), the `DS4_PREFETCH` line's
   CPU-lane-miss share served (25-28 % today - the metric the signal should push up on conversation-heavy decode),
   and the new `recent-pick guesses: %lld handed, %lld of the picks at the layers they led were theirs` line (the
   signal's own recall; 0 handed with the switch off, as before).

## 4. Open questions (for the manager)

1. **Multi-conversation mixing.** The ring is one global table per layer, stamped with the request's seq: with
   several conversations decoding, the newest picks are still the best guess (the conversation that routed most
   recently), and QFN's basic table is the same shape - its solo gate (X2b, `qfn_prefetch.hpp:28-36`: above 1
   conversation decoding the ask hands nothing) rides a serve-loop counter DS4's engine has no equivalent of. If
   the n2 / beside arms show the signal hurting under multi-chat, the port of the solo gate (a conversations-
   decoding count from the serve layer into the engine) is the follow-up.
2. **The heat step.** DS4's heat is the runtime `prof`, not a profile file; QFN's 9070 XT lesson was that corpus
   heat spends copies on experts the CPU lane will not compute (`qfn_prefetch.hpp:41-44` - their lane plan drops
   it). If the card arms show the heat candidates wasting copies, dropping the heat step is a one-line change
   (pass an empty heat vector at the two `pf_heat` call sites); the recents alone are QFN's lane-plan shape.
3. **The default `keep`.** The plan's example is 8; the sweep (4/8/16) decides what ships, and whether the switch
   stays opt-in or becomes a default (the placement-class gate is the card A/B, as with `DS4_PREFETCH` itself).
4. **The ledger and the bench are not in this tree.** `ref/PERF-LEDGER.md` (the evict3 / floors / the 25-28 %
   figure) and `bench/ds4-pf2` are cited from the plan and the ref report; the card arms need them on the card box.
5. **The `m <= 0` edge.** With `DS4_AHEAD`'s device-side guess for a next layer empty (`ahead_layer` null: the
   layer has nothing to read early), `ahead_ask`'s recent pass does not run either (it sits behind the same
   `m <= 0` check as the gate's loop) - the layer has no file-read or store experts there, so the recents would be
   filtered out anyway; `xp_ask`'s recent pass does run (its own eligibility checks), so the ring still gets the
   recents. Believed harmless; the card arms would show it if not.

## 5. Run notes

- **What changed:** `src/ds4/ds4_prefetch_recent.hpp` (new), `src/ds4/ds4_model.cu`, `src/ds4/ds4_model.hpp`,
  `src/ds4/ds4_main.cpp`, `src/ds4/ds4_store.hpp` (comment), `tests/ds4_store_test.cpp`, `docs/SETTINGS.md`,
  `serve/env_switches.py` (generated). Three commits (step 1, step 2, this report), named paths, no attribution
  lines. `serve/qfn_engine.py` untouched.
- **Constraints honoured:** stayed inside the worktree (relative paths only; no /tmp, no /opt/llm, no other
  /data/llm folder - the nvcc and python3 used are the system toolchain and the venv's, as the run rule allows);
  no GPU, no engine, no `nvidia-smi` (nvcc compiled, nothing ran on a card); no sub-agents; no questions asked;
  no `cd`, no `git stash`, no `pkill -f` / `pgrep -f`, no `git add -A`; scratch under `scratch/` only (build
  outputs and the nvcc logs; scratch/ is gitignored); the plan's test module run one at a time, and only that one.