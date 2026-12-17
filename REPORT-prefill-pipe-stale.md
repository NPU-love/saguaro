# REPORT-prefill-pipe-stale - issue #27: a stale saved --prefill-pipe auto b/a

Base 2b17107757 (1.3.11-rc1), branch saguaro/q1-prefill-pipe-stale. Plan: PLAN-prefill-pipe-stale.md, ref/issue-27.md.

Commits: 1de4f0e609 (the fix + its tests), 310faca534 (the docs + the CHANGELOG bullet), this report. Provenance note:
the two code/doc commits were created at 09:43:50 by the earlier (interrupted) process of this same worktree while this
run was still reading the tree; this run re-verified the whole base..HEAD diff hunk by hunk against the plan, rebuilt and
re-ran the plan's test module against the clean HEAD (below), and wrote and committed this report - the plan's remaining
item. The report is force-added past the shared info/exclude (line 1655 names it), the house way for these reports; the
plan's "untracked" note is overruled by the run's instruction to commit it.

## 1. Root cause (from the base code, file:line at 2b17107757)

What the saved row's key covered - layout only:

- `engines/qfn/src/program/generate.cpp:5997-5998` (base): the key handed to the engine is
  `o.pack + " split " + o.layer_split + " on 0" + devs` - the pack (which carries the quant), the split point and the
  cards, nothing else. The file is `prefill-pipe.txt` beside the expert profile (`generate.cpp:5993-5994`), so every
  run on the box with the same pack + split + cards shares the one row.
- `engines/qfn/src/prefill/prefill.cpp:2789` (base): the row format is
  `"<key>\t<r0>\t<eps>\t<chunks>\t<reads>"` - no date, no build, no state; `pipe_auto_save` (base `prefill.cpp:2790-2813`)
  rewrites only the row whose first column matches this run's key.
- `engines/qfn/src/prefill/prefill.cpp:2853-2855` (base): the load matches a row by key prefix alone
  (`l.compare(0, key.size() + 1, key + "\t")`) and `est.load(r0, eps)` puts it in force from the first prompt;
  `prefill.cpp:2860-2861` prints it as "saved by an earlier run ... refined as prompts are read", and the per-read plan
  line prints ": b/a measured" (`prefill.cpp:2932-2935`) - with no hint of when, by what build or under what state it
  was measured.

How a 92 could be saved and then reused for this box: b and a move with everything the key does not name -

- expert residency state / resident budget: b is the per-chunk expert pass (dequantized in VRAM, or streamed over PCIe
  where the experts are not - `prefill.cpp:2720-2732` base); `--resident-budget-gib` (`generate.cpp:830-833, 3812-3815`)
  and the cache size (free VRAM at the start, so what else ran beside the engine) change which experts are in VRAM,
  hence b, by an order of magnitude;
- parallel: `--batch` (`generate.cpp:954`) changes what a stage-chunk overlaps with; `--prefill-pipe auto` is refused
  with `--batch 2+` only under `--repeatable` (`generate.cpp:1328-1333`), so a plain `--serve --batch 2` run with auto
  saves under the same key as a `--batch 1` run;
- engine build: a rebuild that changes the expert kernels or the prompt path moves both b and a; nothing recorded which
  build wrote the row.

Any such run on the box wrote its own b/a under the same pack + split + cards key, and the next start loaded it blind -
the reporter's 92.1 came from one of those runs (the row's own metadata could not say which, that being the bug).

Why it then stayed in charge until the manual A/B traffic: while the stale r plans the chunks, the reads it collects
cannot re-fit it. `pipe_auto::fit` refuses a ring whose chunk sizes do not span 1.25x (`pipe_auto.hpp:36-37`
kMinObs/kMinSpread, `:122-123` base), and r = 92 plans (near-)uniform 1024-token chunks for every prompt size, so no
stage fit forms and the EWMA that follows drift (`pipe_auto.hpp:219-225`, kAlpha 0.1, kMove 0.15 - the value in force
moves only when it is 15 % off) never gets an update. The escape in the issue was the reporter's per-request
`strata_tune.prefill_pipe` A/B traffic (0, 250, 500, ... 2500), which fed the estimator varied chunk sizes; only then
could it fit, and the drift rule walked 92 -> 1030 -> 831 over 14-59 reads. (The quant was covered by the base key via
`o.pack`; the depth term eps and the chunks/reads counts were stored but keyed on nothing and printed nowhere.)

## 2. The fix (commit 1de4f0e609; QFN is the reference engine, design kept small)

- The row key now covers the state (`pipe_auto.hpp:289-352` Row/parse_row/row_key/find_row):
  `generate.cpp:5999-6004` builds layout (as before) plus
  `"parallel %d, resident budget %.2f GiB, expert blob %llu B, build %s"` (o.batch, o.resident_budget,
  expert_layout().max_blob - the quant's blob size - and SAGUARO_BUILD_STAMP, the build hash saguaro.py computes), and
  `generate.cpp:11449-11457` appends the experts'-VRAM share once the caches are filled (cache slots in 10 % buckets,
  "all" when every expert fits). A row from another state is not used: `find_row` (`pipe_auto.hpp:336-352`) takes this
  setup's own row, else the layout's old-format row, and counts the others; the start then says
  "no saved value for this setup (N saved under another state, not used), measuring this PC's b/a ..."
  (`prefill.cpp:2882-2887`). `set_pipe_auto` split into `set_pipe_auto(seed)` +
  `load_pipe_auto(path, layout, state, build)` (`prefill.hpp:193-198`) because the VRAM share is only known after the
  caches are filled.
- The >2x adopt rule (`pipe_auto.hpp:196` kAdopt, `:209` load sets from_saved_, `:228-238`): the first fresh fit after a
  load (n_obs >= kSettleObs, a stage fit formed) replaces the saved value at once when it is more than 2x off it - not
  only through the drift EWMA - and the log says so: "replaced the saved b/a 92 at once: more than 2x off this run's
  first fit" (`prefill.cpp:2840-2842`). Until the check runs, the plan line prints the saved row's description with
  ", saved: not yet checked by this run" (`prefill.cpp:2943-2964`).
- The file stores and the lines print when the value was measured, by which build and from how many reads: rows are now
  `"<layout> | <state>\t<b/a>\t<eps>\t<chunks>\t<reads>\t<date>\t<build>"`   (`pipe_auto.hpp:361-366` format_row;
  `prefill.cpp:2802-2820` saves with the local date and the build), and `describe` (`pipe_auto.hpp:369-375`) prints
  "b/a 92 measured 2026-12-10 by build X from 6 reads" on the start line (`prefill.cpp:2875-2877`) and the plan line.
- Old-format rows still load (`pipe_auto.hpp:310-330` parse_row accepts the 5-column row as old_format, unknown age,
  build and state), under the same >2x rule, and the first save of this setup's row supersedes them (`keep_line`,
  `pipe_auto.hpp:354-359`); other layouts' and other states' rows stay.

## 3. Docs (commit 310faca534)

- `docs/SETTINGS.md:2566`: the `--prefill-pipe` row now carries the setup key, the "no saved value for this setup,
  measuring" start, the date/build/reads the lines print, the 2x replace-at-once rule, the old-row behaviour - and
  `strata_tune.prefill_pipe` per request over the HTTP API: `"strata_tune": {"prefill_pipe": 1000}` in a
  `/v1/chat/completions` body or a config's `"sampling"` block, 0 off / 1 evened out / above 1 a b/a in tokens, that
  request's chunks follow it and the run's own value untouched - for A/B tests without a restart (the serve side already
  wired it: `serve/qfn_engine.py:1969-1972`, unchanged).
- `docs/USING.md:109-111`: `strata_tune` named among the per-request extras with `prefill_pipe` and its A/B use.
- `docs/TUNING.md:36-40`: the saved row's new key/metadata and the 2x rule.
- `CHANGELOG.md:159-171`: the 1.3.11 section's "Fixed: a stale saved `--prefill-pipe auto` value ..." bullet.

## 4. Tests run and results (CPU only; no GPU, no engine binary, no nvidia-smi)

The plan names one test module - unit tests for key matching, the >2x adopt rule and old-format rows - which is
`pipe_auto_test` (engines/qfn/CMakeLists.txt:3015-3019: header-only, include/ + cxx_std_17, no GPU). This host has no
nvcc, so the full engine build / ctest is not possible here; the module was built standalone exactly as its CMake
target does and run against the clean HEAD:

    g++ -std=c++17 -O1 -Wall -Wextra -I engines/qfn/include \
        engines/qfn/src/prefill/pipe_auto_test.cpp -o scratch/pipe_auto_test
    ./scratch/pipe_auto_test        # rc=0, "pipe_auto_test: OK" (log: scratch/pipe_auto_test.log)

- New tests (`pipe_auto_test.cpp:238-317`): saved 92 on a true-500 rig is replaced at once by the run's first fit
  (ev.replaced, ev.saved 92, r0 within 15 % of 500, from_saved() cleared); a saved 700 (within 2x) is not replaced and
  the EWMA keeps walking as before; a one-chunk-size ring forms no fit and the saved value stays unchecked; row
  round-trip (date/build/reads/chunks), comments / short rows / b/a <= 1 are not rows, this setup's row wins, another
  state's row is not used (counted), another layout's row is not used, no own row -> the layout's old-format row loads
  as unknown age, describe()'s two strings, and keep_line drops only this setup's row and the layout's old row.
- The pre-existing estimator/chunk-rule tests pass unchanged, including "saved 1536 on a P40 pair", which the 2x rule
  now converges in 8 reads / 4 moves (it was an EWMA walk of up to 40 reads before).
- serve-tests / tools-tests were not run: the plan names no module of theirs, and the diff touches none of their
  subjects (no serve/, no Python, no setup writers).

## 5. Left to the manager (GPU)

1. The plan's short T4 check: plant a stale old-format row (5 columns, b/a ~92) in `prefill-pipe.txt` beside the expert
   profile, start with `--prefill-pipe auto`, read a fresh 12K prompt: the start line shows the row's unknown age, the
   plan line "saved: not yet checked by this run", the first fit (~830-1030 on that box) logs "replaced the saved b/a
   92 at once: more than 2x off this run's first fit", and the next 12K read plans 3072+ token chunks at ~1.6K tok/s.
2. A full CUDA engine build on a card host (no nvcc here) and `ctest -R pipe_auto_test`, to compile prefill.cpp /
   generate.cpp as part of the engine (the standalone build above covers the header's logic only).

## 6. Open questions

1. The VRAM-residency part of the state keys on the caches' capacity (`ExpertCache::slots()`, expert_cache.hpp:123) in
   10 % buckets, not on `resident()` (the slots actually claimed): two runs with the same cache size but different
   profile fills share a row. The plan asked for "expert residency state or resident budget"; the resident budget is in
   the key exactly, and the residency is the coarse bucket - revisit if a real box shows two states colliding.
2. The state does not name `--kv` / `--kv-resident` / max-context: attention's per-token cost a could move with them.
   The plan's list did not include them and the row carries the fitted depth term eps; noted, not added.
3. A re-save re-stamps the row: when a loaded value within 2x is later moved by drift, the saved row's date/build/reads
   become this run's (the value was confirmed by this run's reads, so "measured <date>" reads as "last measured/saved
   by"). The original measurement age is visible only until the first save.
4. A hand cmake build has no stamp (SAGUARO_BUILD_STAMP "unknown", CMakeLists.txt:37-43), so hand builds share one key
   component; the saguaro.py-built engines each carry their own hash.
5. The plan's "REPORT untracked" vs the run instruction to commit it: committed via force-add past info/exclude (see the
   provenance note above) - the manager may drop it from the tree the way int-1311a's addendum left the other task files.