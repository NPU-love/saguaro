# REVIEW-RESULT - ds4-stock-config-parity: MERGE-WITH-NITS

Reviewed `git diff 4c1ddb5c4c..HEAD` (the three step commits f2d9c39939 / 0c430d0e3d / 0b1f8df16f and the report
97a0c968ea; 7 files, +554/-10) read-only against PLAN-ds4-stock-config-parity.md and
REPORT-ds4-stock-config-parity.md. No correctness bug found. The plan's routing is faithful: the one general key
that meets its "exact, measured" bar (SAGUARO_DS4_READER) is now the engine's default, load-gated, with the opt-out
byte-identical to the old default-off path; the other 26 live keys go to the setup by detected hardware in three
classes that merge UNDER the config before's and `--env`'s (user wins); `--parallel` gains a multi-GPU default
capped at 4 and fit-lowered; `--prefill-chunk` is left to the engine's own RAM/VRAM rule; the drafter's keys and
the 11 answer-changing/box-owned keys stay out, each pinned absent by the new tests with its reason. Four NITs -
one whitespace, two comment/log observability, one test-hygiene; none blocks the merge or the card batch.

## What was checked (and how)

- **The net diff read file by file**: saguaro.py (the three classes at :9160-9228, `ds4_tuning_env` :9231,
  `DS4_PAR_MAX`/`ds4_parallel_default` :9257-9276, `ds4_parallel` :9279-9289, the merge + setup line at :9370-9375,
  the `--parallel` default block at :9321-9326, `set_up_ds4`'s `par` at :9445), tools/test_setup_ds4.py (the
  `fake_pc` pins at :238-245, LiveBoxParity :590-757), src/ds4/ds4_model.cu (`reader_env` :2793-2799),
  src/ds4/ds4_model.hpp (:320-321), docs/DIVERGENCE.md's DS4 #2 row, CHANGELOG.md's two 1.3.10 bullets.
- **Feature-OFF byte-identity, both directions**:
  - saguaro.py - a box matching no class gets `tuning = {}` (saguaro.py:9231-9256: `sm75_only` is `bool(cards)`-guarded
    and all-cards-7.5; the host class needs sockets >= 2; the split class 2+ GGUF cards, AMD aside), so
    `merge_env(tuning, ...)` at :9370 is term-for-term the old `merge_env(ds4_ram_env(...), parse_env(...))`, the
    `if tuning:` setup line (:9372) stays silent, and `ds4_parallel_default` returns 1 on one GPU / AMD / an unread
    card or RAM size (:9262-9268) so nothing is written - the config and its line output are what the base wrote.
    On a matching box the only additions are the class keys and the optional `--parallel` (the feature itself).
    `keep_args` keeps `--parallel` from the config before before the new `elif` (:9318-9326), so a kept value (1
    included) still wins over the default; `set_up_ds4`'s recommendation reads the same `ds4_parallel` (:9445), so
    the context recommendation and what is written agree.
  - the READER flip - `SAGUARO_DS4_READER=0` reads off (ds4_model.cu:2796: `v == nullptr || atoi(v) != 0`), so
    `rd_setup()` is not called (:6161), `rd_ok` stays false (:2800), `bg_reader` false and the gate null
    (ds4_main.cpp:2752, 2762) - the old default-off path exactly. Unset-on is the plan's intended default change,
    and the load gates it with a reason per refusal: no chunked prompt path, one conversation (`sqs.size() < 2`),
    a tensor-parallel layer, streams/buffers not making (ds4_model.cu:24058-24092, each `fprintf(stderr, ...)`).
- **Locks, threads, stdout**: no new lock and no acquire anywhere in the diff; `reader_env` is a function-local
  static (thread-safe init, read-only after). `rd_setup`'s worker threads are the pre-existing reader machinery -
  now reachable by default only where `--parallel 2+` with a chunked prompt path and no TP layer holds, which is
  the feature, and every reader line is stderr (ds4_model.cu:24063, 24090, 24098; ds4_main.cpp:2778); the stdout
  T-stream is untouched. The setup's `ok()` lines are the config step's own stdout, as the family's are.
- **Generated files**: `git diff 4c1ddb5c4c..HEAD --stat -- serve/` is empty - serve/qfn_engine.py and
  serve/env_switches.py untouched, nothing QFN's changed. Re-ran `tools/gen_env_switch_table.py --check`: rc 0.
  env_switches.py is a name-only frozenset (no defaults recorded), so the READER default flip cannot stale it;
  the flip adds no env name, so no regeneration was owed.
- **Tests that really exercise the change**: ran the plan's named module once,
  `python3 -m unittest tools.test_setup_ds4` -> **Ran 108 tests, OK** (5.3 s; the 97 prior + the 11 new).
  LiveBoxParity drives the real `write_config_ds4` on the plan's 4x T4 + 2-socket profile and asserts the exact
  env (the 26 class keys at their live values plus EP/EP_PAIRS/SLOT_DIR, the 11 stayed-out keys absent with the
  reason, no CUDA_DEVICE_ORDER), the gates (one T4 - cards' class alone, no `--parallel`; arch 80 - no sm_75
  tuning; one socket - no host class; AMD - no T4/split; EXL3 - no split), the config-before/`--env` precedence,
  `--parallel` given/kept/default/capped-at-4/fit-lowered-to-nothing, PIN_THREADS min(cores, 32) and unread-cores
  silence, and READ_HELP's i:i+n//2 pairs (0:1 on two/three, 0:3,1:4,2:5 on six). The counts check out by hand:
  T4 12 + HOST 6+PIN_THREADS + SPLIT 6+READ_HELP = 26; the LIVE dict's 38 minus NOT_WRITTEN's 11 minus EP = 26.
  `test_fresh`'s exact-args assertion survives the new default because its pc carries no `vram_gb`
  (`min(vrams) <= 0` -> 1); the prior cases are unchanged, and `fake_pc`'s new `qfn_cpu_info`/`mem_gb` pins
  (:244-245) keep every config test host-independent.
- **The build record, from scratch/build-parity.log (not rebuilt)**: 106/106 steps, `saguaro-ds4` linked; exactly
  41 warning lines, the per-file split as the report claims (exl3.cu 14, weights.cpp 9, glm_fast.cu 8,
  ds4_kernels.cu 7, shared_expert/s2_gemv_quads/glm_ffn 1 each) and zero in ds4_model.cu / ds4_model.hpp /
  ds4_main.cpp - step 3's C++ change compiled clean on the production line (nvcc 13.1, sm_75,
  MAYA_NATIVE_EXPERTS=ON).
- **The report's citations spot-checked, all hold**: serve/server.py:3657 (child_env writes CUDA_DEVICE_ORDER for
  every NVIDIA config); ds4_model.cu:4914-4929 (the prefill-chunk auto rule - `cpu_share >= 0.4 ? 8192 : 4096`,
  the `prompt chunk %d (about %.0f%% ...)` line open question 1 names); ds4_model.cu:15271+ (SETTLE_MS opt-in);
  src/ds4/ds4_prompt_mem.hpp:60 (`kRingMaxMB = 400` - the RING_MB unset rule's cap, so the class's 400 is the
  unset rule's own ceiling); docs/DIVERGENCE.md:257 ("`--parallel 8` (no gain, keep 4)"); docs/SETTINGS.md:1502
  (DECODE_TRIM bit 8 is the drafter's hand-offs - so 7 = 1|2|4 with the stock drafter off is right); the
  FLOW_DIRECT row's 28K 88.4 -> 66.0 s / 100K 239.3 -> 183.2 s and "opt-in until measured more widely";
  include/maya/platform/saguaro_env.hpp:10 (`saguaro_env("DS4_READER")` reads SAGUARO_DS4_READER, no bare
  fallback); `set_up_ernie` calls `write_config_ernie` (saguaro.py:9810), so ERNIE's config takes none of the
  classes - the report's "ERNIE untouched" holds; `check_pc` fails intel/metal before DeepSeek's config is
  written, so the classes' `not hip` gate is exhaustive (backends cuda/hip only); `_cc` (tools/qfn_fit.py:364)
  reads a missing or AMD "gfx..." arch as 0, so hand-written and AMD cards never take the T4 class.
- **Merge precedence**: `merge_env` (saguaro.py:5655-5668) merges left to right with `--env KEY=` dropping - the
  classes are the bottom layer (:9370), so the config before's env (including a hand's bare DS4_* name, rewritten
  to its SAGUARO_ twin) and `--env` always win over them, and `--env SAGUARO_DS4_X=` can still drop a class key.
  EP's refusals read the merged env after the classes (saguaro.py:9376) but none of the class keys is a refusal
  key, so no interference.
- **No paths outside the repo, no secrets**: the diff adds none (the tests' /m/... and /models paths are fakes
  never touched - `ds4_pack_has_vision` handles the missing pack); `qfn_cpu_info`'s /sys read is the family's
  existing pattern. `git diff --check 4c1ddb5c4c..HEAD` clean.

## How the tests were run here (the no-GPU rule)

The plan's named module was run once, as above, with `scratch/bin/nvidia-smi` - a silent exit-0 stub, scratch/
is git-ignored - first on PATH: LiveBoxParity (like the prior cases at tools/test_setup_ds4.py:200, :1312,
:1384) reaches `saved_calibration` -> `hardware_key` -> `S.gpus()` unpatched, which shells out to the real
nvidia-smi; the stub keeps the cards untouched (they serve other work) and `S.gpus()` empty, which is harmless to
every assertion (see NIT-4). No CUDA/HIP test binary, no engine, no HIP compile, nothing outside the worktree
read or written by me (one /sys read was refused by the tool boundary and dropped). The GPU work stays owed to
the manager as REPORT §5 lists it (the parity load on the live box's hardware with the byte-compare/KL split, the
start-log lines that settle the open questions, the READER flip's card behaviour, `--parallel`'s default on real
boxes, PIN_THREADS' cores premise, the split class's wider measurement, the HIP compile if a ROCm box joins, the
arch tables' member A/B) - none of it was run here, and nothing in the diff requires a GPU to review.

## Findings

### NITs (none blocks)

1. **docs/DIVERGENCE.md:152** - the edit left a run of spaces where a line break was: "got 0.14 tok/s.    Where:"
   (the old "…tok/s." / "Where: …" two-liner joined with four spaces). Cosmetic; the row reads the same.
2. **src/ds4/ds4_model.cu:18405-18407** - the EP start's INFO line ("what runs beside it", said when
   SAGUARO_DS4_EP=1) lists keys through the `on(k)` lambda at :18388-18391 - set, non-empty, not "0" - so
   DS4_READER, now on by default and unset in a stock config, drops off that line even while the reader is on.
   Log-only and the reader's own line (:24098 "DS4_READER: on …") is the truthful one, but on the live box's
   class the two lines now disagree about the reader; a future default-on key listed there would misreport the
   same way. Worth reading the real state (`reader_env()`/`rd_ok`) for the default-on names, or dropping DS4_READER
   from that list.
3. **src/ds4/ds4_main.cpp:2748** - the serve loop's comment still opens "DS4_READER=1 (logs/maya/PLAN-ds4-reader.md)"
   - stale against the flip (the matching notes in ds4_model.cu:2787-2793 and ds4_model.hpp:320-321 were updated,
   this one was not). Comment-only.
4. **tools/test_setup_ds4.py:590-620** - LiveBoxParity's setUp pins ROOT/say/ok/step/warn/mem_gb but not CAL_STORE
   or S.gpus (fake_pc pins both, :238-245), so every `write()` shells out to nvidia-smi through `hardware_key`
   and reads the host's ~/.config/saguaro/calibration.json - the module's docstring says "No GPU, no network" and
   the house rule keeps a run inside the worktree. The assertions stay host-independent in fact (CAL4.KEYS is only
   `--tp`/`--cpu-threads`, tools/calibrate_ds4_tp.py:47, and no LiveBoxParity assertion collides with either; the
   exact env dict is untouched by a calibration), and the unpinned pattern is inherited (the prior calls at :200,
   :1312, :1384 do the same) - but the new class is the one that asserts the most, and fake_pc shows the fix.

### INFOs (no action owed)

- The READER flip is a deliberate default change the plan asks for ("general ones -> engine defaults where safe"),
  not a feature-OFF regression: the OFF path (`=0`) is the old default-off path term for term (above), and the
  on-path is the pre-existing, measured, load-gated reader (DIVERGENCE #2's figures, cited in the CHANGELOG and
  the docs rows, match the tree's docs).
- The `--parallel` default changes stock-setup output on multi-GPU NVIDIA boxes that match no class gate either
  (e.g. 4x A100): `ds4_parallel_default` (saguaro.py:9259-9276) checks backend, card count and memory only -
  the classes' hardware gates do not apply to it. That is the plan's "--parallel / --prefill-chunk by RAM/VRAM
  like the other families" ask, DIVERGENCE #17's measurement is the 4x T4's, and REPORT open question 4 / §5's
  item 4 name the real-box confirmation owed; the fit-lowering and the 1-floor keep it conservative where the
  memory is unread or tight.
- The split class's gate is the cards', not the box's (FLOW_DIRECT's SETTINGS row is "opt-in until measured more
  widely") - REPORT open question 7 and §5's item 6 disclose and own that; the class's comment says the same.
- DECODE_TRIM 7 (bit 8 out, the drafter's) and the DRAFT_* keys' absence are consistent with the config's
  `--dspark none` (saguaro.py:9339-9340) until a calibration turns drafting on; if a calibration later turns it
  on, the class's DECODE_TRIM stays at 7 by design (the plan's drafter rule) - noted, not a defect.
- The report's §3 file list matches the diff exactly (saguaro.py, tools/test_setup_ds4.py, ds4_model.cu,
  ds4_model.hpp, DIVERGENCE.md, CHANGELOG.md, the report); serve/ and VERSION untouched as claimed; the smoke
  script and the build tree stay in scratch/ (git-ignored).

## Verdict

MERGE-WITH-NITS - no correctness bug; the feature-OFF paths are byte-identical in both directions (the setup's
classes on non-matching hardware, the reader at `=0`); the generated files are untouched and current; the plan's
named test module passes 108/108 with the new cases asserting the plan's profile exactly; the build record checks
out warning-for-warning. The four NITs are cosmetic or observability-only and can ride with the manager's card
batch (REPORT §5, which lists every GPU item owed - none was run here).