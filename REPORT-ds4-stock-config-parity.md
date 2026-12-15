# REPORT-ds4-stock-config-parity - the stock DeepSeek setup now writes the live 4x T4 + 2-socket box's tuning

Plan: PLAN-ds4-stock-config-parity.md (untracked, per the house rule). Base: int-ds4-1310 (4c1ddb5c4c).
Branch: saguaro/q1-ds4-stock-config-parity. No GPU was run, no engine started, nothing outside the worktree was
read or written; the engine was built (compile only) and the plan's named test module was run once.

## 1. What the plan asked, and what landed

`./saguaro.sh --setup --model DeepSeek-V4.1-Flash-1214` wrote ref/stock-1214-mangonel.json: SAGUARO_DS4_EP,
SAGUARO_DS4_EP_PAIRS and SAGUARO_DS4_SLOT_DIR, and nothing else - while the hand-tuned live config on the same
box (ref/live-1017-mangonel.json) carries ~38 more switches and two args, and its stock load took 30+ min
(copying CPU-lane experts at ~90 MB/s) against the live 107 s. This run audits every live key against the
engine's current default, classifies it (general vs hardware: T4/sm_75, multi-card, NUMA/host), and routes it
the way the plan says:

- **general -> engine default where safe (exact, measured):** exactly one key qualified - `SAGUARO_DS4_READER`
  (step 3): general (the server's gain, not the box's), exact with no concurrency and measured (docs/DIVERGENCE.md's
  DS4 #2, citing ref/PERF-LEDGER.md:556-562), and the load already gates it (rd_setup: --parallel 2 or more, a
  chunked prompt path, no tensor-parallel layer, streams/buffers must make - each refusal said with its reason).
  `reader_env()` now reads unset as on; `SAGUARO_DS4_READER=0` opts out. Every other general live key is either
  already the engine's default, answer-changing (the plan's engine-default bar is "exact, measured"), or an exact
  behaviour answer with no speed measurement - each is in the table below with where it stays and why.
- **hardware -> write_config_ds4 by detected hardware** (steps 1-2), in qfn_fit's plan shape (the T4_ENV gate's
  own rule: the box a setting was measured on gets it, no other box does):
  - `DS4_T4_ENV` - every chosen card compute capability 7.5 (`qfn_fit.sm75_only`): the live box's per-card tuning.
  - `DS4_HOST_ENV` - a two-socket-or-more Linux CPU (`qfn_cpu_info`'s /sys read; Windows/other platforms read 0):
    the load/copy/NUMA tuning, `SAGUARO_DS4_PIN_THREADS` computed as the host's physical cores capped at the
    engine's 32 (the live 16's rule).
  - `DS4_SPLIT_ENV` - two or more cards' GGUF packs (not AMD): the read helper / borrow / flow tuning,
    `SAGUARO_DS4_READ_HELP` computed as the cards paired in turn `i:i+n//2` - the live `0:2,1:3`'s own shape.
  - The classes merge UNDER the config before's env and `--env` (a user's setting always wins), and the setup says
    in one line what it wrote. The per-arch tables (src/ds4/ds4_arch_defaults.cpp) gained no members: their
    admission rule (measured exact AND faster on the arch) is the manager's card task, as the sm_75 row's own note
    says - and the two sm_75 candidates there are answer-changing, which the rule excludes by construction. The
    T4 class is the setup-side equivalent until those rows are measured.
- **--parallel / --prefill-chunk by RAM/VRAM like the other families:**
  - `--parallel`: the setup now defaults it on a multi-GPU NVIDIA box to the cards' own count capped at
    `DS4_PAR_MAX` 4 (docs/DIVERGENCE.md's DS4 #17: "--parallel 8 (no gain, keep 4)"), lowered while that many
    conversations' smallest-context caches do not fit the VRAM + RAM spare `ds4_recommended_context` counts;
    `--parallel` given now or kept from the config before (1 included - it is a choice) still wins; one GPU, AMD
    or an unread card/RAM size: nothing written, the engine's own 1. `set_up_ds4`'s context recommendation reads
    the same `ds4_parallel`, so the two agree.
  - `--prefill-chunk`: NOT written - the engine already has the RAM/VRAM rule (ds4_model.cu:4914-4929: the chunk
    by the share of the experts on the CPU lane, under 40% 4096, 40% and above 8192; docs/SETTINGS.md's
    `--prefill-chunk` row; the live 8192 is what the auto rule is on a box whose CPU lane holds most of the
    experts). Writing a fixed 8192 would override that adaptive rule on boxes where 4096 is right. Open question
    1 names the start-log line that settles whether the auto rule picks 8192 on the live box's class.
- **model-specific drafter keys stay out** (the plan's rule): `SAGUARO_DS4_DRAFT_VRAM` / `SAGUARO_DS4_DRAFT_COST`
  are not written - the stock config runs `--dspark none` until the speed calibration finds drafting pays - and
  `SAGUARO_DS4_DECODE_TRIM`'s bit 8 (the drafter's hand-offs) stays out of the written value (7 = bits 1|2|4).

## 2. The table the plan names: key | live value | engine default now | where it goes | evidence

"Default now" is what the engine reads with the key unset (grep of the read site in src/ds4). "Where it goes"
names the step-1 class (T4 / HOST / SPLIT), the engine default (step 3), or "stays" with the reason. Evidence is
the in-tree record (the ledger itself, ref/PERF-LEDGER.md, is not in this tree; docs/DIVERGENCE.md cites it by
line). Live = ref/live-1017-mangonel.json; stock-before = ref/stock-1214-mangonel.json.

| key | live | engine default now | where it goes | evidence |
| --- | --- | --- | --- | --- |
| SAGUARO_DS4_EP | 1 | off (0) | already written by the setup (ds4_ep_pairs: GGUF, 2+ NVIDIA cards, none of the refusals) - unchanged | saguaro.py:9128-9157; SETTINGS.md's EP row (4x T4: decode solo 12 -> 23 tok/s); DIVERGENCE #17 |
| SAGUARO_DS4_EP_PAIRS | (unset: the engine's 0:1,2:3) | 0:1,2:3 | already written by the setup on the cards it chooses - unchanged | saguaro.py:9142-9157; SETTINGS.md |
| SAGUARO_DS4_SLOT_DIR | the install's sessions folder | the engine's own <pack>/slots | already written by the setup (var/slots) - unchanged | saguaro.py write_config_ds4's slot block |
| CUDA_DEVICE_ORDER | PCI_BUS_ID | CUDA's own (fastest first) | stays out of the config: the server's child_env writes it for every NVIDIA config | serve/server.py:3657 |
| SAGUARO_DS4_SETTLE_MS | 0 | 0 / off ("opt-in until measured") | stays: the live value IS the default | ds4_model.cu:15271-15281 |
| SAGUARO_DS4_SLOT_KEEP | 1 | on since 1.2.5 | stays: the live value IS the default | DIVERGENCE #13; ds4_main.cpp:836's store |
| SAGUARO_DS4_SLOT_GB | 64 | 0 / auto (the folder's use + free space less the 16 GB floor) | stays: the live 64 is a box's own cap; auto adapts to the disk; "Gain: not measured (a behaviour change)" | SETTINGS.md's SLOT_GB row; DIVERGENCE #13 |
| SAGUARO_DS4_RING_MB | 400 | by the link, capped at the same 400 | T4 class (400): the live box's ring ran at 390-400 in its flow measurements; the unset rule never exceeds 400 anyway | SETTINGS.md's RING_MB row (#609); SETTINGS.md:1086; ds4_model.cu:6632-6656 |
| SAGUARO_DS4_COPY_INTERLEAVE | 1 | off | HOST class: the mechanism is the two-socket's (one part, pages interleaved over the nodes, one pool over every core) | ds4_model.cu:1806, 9988-9991 |
| SAGUARO_DS4_ATTN_GH | 2 | 1 | T4 class: "the same bits at any G" (load-exact), speed unmeasured per arch - a class member, not an engine default (the plan's bar) | ds4_kernels.cu:5515-5527; ds4_arch_defaults.cpp's sm_75 audit |
| SAGUARO_DS4_ROUTE_FUSE | 2 | 0 | T4 class: "the same bits, checked at load"; the fusion family is "byte-identical by its load-time check but unmeasured for speed per arch" | SETTINGS.md:1450; ds4_arch_defaults.cpp's sm_61/sm_75 rows |
| SAGUARO_DS4_HC_FUSE | 2 | 0 | T4 class: same family ("the same bits, checked at load") | SETTINGS.md:1449; ds4_model.cu:1813-1829 |
| SAGUARO_DS4_HEAD_COLS | 16 | 8 | T4 class: "the same logits at any count"; a GGUF head's rows (a no-op where the pack has no GGUF head) | SETTINGS.md:1492; ds4_model.cu:4695-4703 |
| SAGUARO_DS4_DECODE_TRIM | 7 | 0 | T4 class: "each exact, checked at load"; 7 = bits 1\|2\|4 - bit 8 is the drafter's hand-off and the stock drafter is off | SETTINGS.md:1502; ds4_model.cu:1816-1822 |
| SAGUARO_DS4_HC_MIX_SPLIT | 2 | 0 | T4 class: "the same bits every way; opt-in until measured" (=2 is NVIDIA's side stream; =1 the AMD stream's) | SETTINGS.md:1484; ds4_model.cu:2268-2274, 4670-4679 |
| SAGUARO_DS4_ROUTER_BF16 | 1 | NVIDIA off / AMD on | T4 class: "the same bits (gemv_f32 widens each value exactly; DS4_ROUTER_CHECK=1 compares them at load)", half the router's bytes; AMD's default is already 1 | ds4_model.cu:3965-3975 |
| SAGUARO_DS4_INDEX_TC_SM75 | 1 | 0 | T4 class: answer-changing (KL 0.0151 accepted against the par5 calibrator's 0.0258) - the live box's accepted class, its cards' arch; NOT an engine default (the plan's bar) and NOT an arch-table member (the tables' admission rule is exact-only) | DIVERGENCE #7; ds4_kernels.cu:4754-4771; ds4_arch_defaults.cpp's sm_75 row |
| SAGUARO_DS4_ATTN_V7_T4 | 1 | 0 | T4 class: v7's 93 KB does not fit the T4's 64 KB; the sums are a rounding class (v7's tensor-core sums against the packed kernel's FP32 per row) - same treatment as INDEX_TC_SM75 | DIVERGENCE #9; ds4_kernels.cu:5183, 5449; ds4_arch_defaults.hpp's header |
| SAGUARO_DS4_ROUTER_T | 16 | 8 | T4 class: the prompt's router rows a block (the kernel as it was: 8 and 1) | ds4_kernels.cu:4649 |
| SAGUARO_DS4_ROUTER_RW | 2 | 1 | T4 class: the rows a warp | ds4_kernels.cu:4649 |
| SAGUARO_DS4_FLOW_DIRECT | 1 | off | SPLIT class: "the same bytes, the same results"; measured on 4x T4 with YOCO_FLOW+COMBINE_ROWS: a 28K read 88.4 -> 66.0 s, 100K 239.3 -> 183.2 s - "opt-in until measured more widely" (open question 7) | SETTINGS.md:1086; ds4_model.cu:7528, 7855 |
| SAGUARO_DS4_YOCO_FLOW | 1 | off | SPLIT class: the layer split's skip on the flow (a split reads every layer on every row without it) | SETTINGS.md:1107; ds4_model.cu:24631-24633 |
| SAGUARO_DS4_COMBINE_ROWS | 1 | off | SPLIT class: "the same sums in the same order"; a small prompt ring paid ~8 s of combines in a 28K read on a T4 | SETTINGS.md:1088; ds4_model.cu:8362-8365 |
| SAGUARO_DS4_BORROW | 1 | off | SPLIT class: the prompt path's borrow of the experts' VRAM slots - 7.2 GB more experts in VRAM from it alone, with the read helper's family (read -11.7 %, decode +3..11 %) | DIVERGENCE #1; ds4_model.cu:1561, 1597-1600 |
| SAGUARO_DS4_FAT_LENT | 1 | off | SPLIT class (the #1 family): a lent VRAM expert streamed for a read takes the path it takes from VRAM - lending does not change the read's sums' kind | DIVERGENCE #1; ds4_model.cu:7923-7931 |
| SAGUARO_DS4_READ_HELP | 0:2,1:3 | off | SPLIT class, computed: the cards paired i:i+n//2 (0:2,1:3 on four, 0:1 on two/three, an odd last card without a helper as EP_PAIRS leaves it); NUMA-aware pairing is open question 5 | DIVERGENCE #1; ds4_model.cu:1512, 1601-1620, 6697 |
| SAGUARO_DS4_READ_HELP_SHARE | 0.5 | off | SPLIT class: the helper runs half the prompt's streamed experts | DIVERGENCE #1; ds4_model.cu:1605-1608 |
| SAGUARO_DS4_NUMA_STAGE | 1 | off | HOST class: every card's pinned hand-off/staging buffers on its own NUMA node - solo +4.4 %, n2 +6.3 %, reads +1.5 %; KL 0.0078 vs the live-x-live floor 0.0064 (bar 1.5x); the engine self-gates to 2+ nodes | DIVERGENCE #4; ds4_model.cu:3313-3329 |
| SAGUARO_DS4_LEND_SHADOW | 1 | off | HOST class (#10's trio, measured together): the lending devices' shadows pinned at load - a hand-back 4 s -> 0.38 s | DIVERGENCE #10; ds4_model.cu:1565-1596 |
| SAGUARO_DS4_PIN_OVERLAP | 1 | off | HOST class (#10): the copies pinned while they are filled - load 96.5 -> 79 s, reads -3.4 % | DIVERGENCE #10; ds4_model.cu:10177, 10602-10604 |
| SAGUARO_DS4_PIN_THREADS | 16 | 8 | HOST class, computed: the host's physical cores capped at the engine's 32 (the live 16's rule; cores unread: the engine's 8 stands) - open question 6 | DIVERGENCE #10; ds4_model.cu:10617 |
| SAGUARO_DS4_COPY_DIRECT | 1 | off (Linux-only path) | HOST class: the expert data through the direct-I/O descriptors, "the exact bytes are then copied to the NUMA destination" | SETTINGS.md:1887-1897; ds4_model.cu:9965-9971 |
| SAGUARO_DS4_COPY_THP | 0 | 1 (MADV_HUGEPAGE) | HOST class: no MADV_HUGEPAGE on the copies (no compaction at each fault) - "the same bits either way" | SETTINGS.md:1938; ds4_model.cu:1807, 9995-9997 |
| SAGUARO_DS4_ELASTIC_CONV | 1 | auto (-1): on where the cards can back a conversation past the pool | stays: the auto IS on for the live box's layout; the live 1 forces it (open question: forcing vs auto on a box that cannot - the setup keeps the engine's judgment) | DIVERGENCE #3; ds4_model.cu:1992-2004 |
| SAGUARO_DS4_RESTORE_POINTS | 16 | 4 | stays: exact (DIVERGENCE #12) but "Gain: not measured as a speed number" - the plan's engine-default bar wants measured; the manager's call (open question 4) | DIVERGENCE #12; SETTINGS.md:2090; ds4_model.cu:12295-12299 |
| SAGUARO_DS4_REWIND | 1 | off | stays: same as RESTORE_POINTS (the #12 pair; exact, unmeasured) | DIVERGENCE #12; ds4_model.cu:1964-1970 |
| SAGUARO_DS4_PICK_MAX | 128 | auto (unset = 2048) | stays: answer-changing at near-ties (KL <= 0.020 on 6/6) - the acceptance was the live box's; open question 2 | DIVERGENCE #6; ds4_model.cu:1438-1439, 6187-6189 |
| SAGUARO_DS4_PREFETCH | 1 | 0 | stays: answer-changing at near-tie splits ("waived by Ken" for the live box); open question 2 | DIVERGENCE #5; ds4_model.cu:15470-15474 |
| SAGUARO_DS4_READER | 1 | off before this run; ON since step 3 | ENGINE DEFAULT: the one general key that is exact (with no concurrency - reads are not bit-repeatable even alone) and measured (the other chat during a 61K read 0.15 -> 9.9-10.5 tok/s, 41-49 % of solo; that read's first token +23 %; arrivals 39-46 s vs 74-83 s); the load gates it and says the reason | DIVERGENCE #2 (citing ref/PERF-LEDGER.md:556-562); ds4_model.cu:2787-2800, 24057-24066 |
| SAGUARO_DS4_DRAFT_VRAM | 32 | (the drafter's load-time defaults, ds4_main.cpp:2010) | stays out: the plan's drafter rule - the stock config runs --dspark none | DIVERGENCE #14; saguaro.py write_config_ds4's --dspark none |
| SAGUARO_DS4_DRAFT_COST | 1 | off ("opt-in until measured on GPUs") | stays out: the drafter rule (and unmeasured) | SETTINGS.md:1110; DIVERGENCE #14 |
| --parallel 4 | 1 | the setup's default now: min(cards, 4), fit-checked (ds4_parallel_default); given/kept wins | setup writes it on a multi-GPU NVIDIA box ("--parallel 8 (no gain, keep 4)") | DIVERGENCE #17; saguaro.py DS4_PAR_MAX/ds4_parallel_default/ds4_parallel |
| --prefill-chunk 8192 | auto: 4096 / 8192 by the CPU lane's share | NOT written: the engine's own RAM/VRAM rule is the plan's "by RAM/VRAM" (open question 1 settles the live box's figure) | SETTINGS.md's --prefill-chunk row; ds4_model.cu:4900-4929, 6359+ |

Keys the stock config gains over ref/stock-1214-mangonel.json on the live box's profile: the 26 class keys +
`--parallel 4` (and EP/EP_PAIRS/SLOT_DIR, which it already had). The 11 keys that stay out are pinned absent by
LiveBoxParity with the reason in its docstring.

## 3. What changed, per file

- **saguaro.py** (step 1, f2d9c39939): `DS4_T4_ENV` / `DS4_HOST_ENV` / `DS4_SPLIT_ENV` with the per-class evidence
  comments; `ds4_tuning_env(pc, gguf, cpu)` (the gates: sm75_only / sockets >= 2 / 2+ cards' GGUF, AMD aside from
  the cards' and split's classes); `DS4_PAR_MAX`, `ds4_parallel_default`, `ds4_parallel`; `write_config_ds4`
  merges the classes under the config before's and `--env` and says what it wrote in one line, and gains the
  `--parallel` default block (given/kept still wins); `set_up_ds4`'s `par` now reads `ds4_parallel` so the context
  recommendation agrees with what is written. ERNIE's and MM3's setups are untouched (the plan's scope is the
  DeepSeek config; ERNIE runs on the same engine but is another family's setup - noted, not changed).
- **tools/test_setup_ds4.py** (step 2, 0c430d0e3d): `fake_pc` pins `qfn_cpu_info` (one socket, cores unread) and
  `mem_gb` (183 GB) so every config test is the same on any host; the new `LiveBoxParity` class - the plan's
  "tests for write_config_ds4 on a 4x T4 + 2-socket host profile" - 11 cases (section 4).
- **src/ds4/ds4_model.cu** (step 3, 0b1f8df16f): `reader_env()` reads unset as on (=0 off), the head comment says
  the default, the evidence and the gate.
- **src/ds4/ds4_model.hpp** (step 3): `reader_on()`'s note says the default.
- **docs/DIVERGENCE.md** (step 3): the DS4 #2 row now reads "on by default since 1.3.10, `=0` off" with the gate.
- **CHANGELOG.md** (step 3): two bullets under 1.3.10 - the READER flip with DIVERGENCE #2's measured figures, and
  the setup parity (the classes, `--parallel`'s rule, `--prefill-chunk` left to the engine). VERSION untouched
  (the manager releases).
- **serve/env_switches.py**: unchanged - no new env names (the generator's `--check` rc 0 re-run, section 4).
- **serve/qfn_engine.py**: untouched (nothing QFN's changed).
- This report (step 4), force-added past the shared info/exclude that names it, the house way. PLAN-ds4-stock-
  config-parity.md and ref/ stay untracked; scratch/ (the smoke script, the build tree and its logs) stays out.

## 4. Tests run and their results (the plan's named module, one at a time; CPU only)

| run | what | result |
| --- | --- | --- |
| `python3 -m unittest tools.test_setup_ds4.LiveBoxParity -v` | the new class alone, first | 11/11 ok |
| `python3 -m unittest tools.test_setup_ds4` | the plan's named module, whole | **Ran 108 tests, OK** (the 97 prior cases unchanged and passing - fake_pc's two new pins keep their configs the same on any host; 11 new) |
| `python3 tools/gen_env_switch_table.py --check` | the generated env table is current | rc 0 (no new names: every class key is an existing engine switch) |
| `cmake -S . -B scratch/build-parity ... -DMAYA_ENABLE_CUDA=ON -DCMAKE_CUDA_ARCHITECTURES=75 -DMAYA_NATIVE_EXPERTS=ON -DMAYA_BUILD_TESTS=OFF -DCMAKE_CUDA_COMPILER=/usr/local/cuda-13.1/bin/nvcc` + `cmake --build scratch/build-parity --target maya-ds4 -j 40` | the engine build for step 3's C++ change (compile only - no GPU run, no engine started) | configure rc 0; build **rc 0**, 106 steps; maya-ds4's 13 translation units compiled (ds4_model.cu under nvcc 13.1 for sm_75) and `saguaro-ds4` linked; the 41 warning lines are exactly the pre-existing per-file baseline (exl3.cu 14, weights.cpp 9, glm_fast.cu 8, ds4_kernels.cu 7, shared_expert/s2_gemv_quads/glm_ffn 1 each - the int-ds4-1310 record's own breakdown), **zero in ds4_model.cu / ds4_model.hpp / ds4_main.cpp** |
| `python3 scratch/smoke_parity.py` (scratch, untracked) | the new helpers by hand before the tests | 26 keys on the 4x T4 + 2-socket GGUF profile (READ_HELP 0:2,1:3, PIN_THREADS 16), 12 on one T4 + one socket, no split keys on EXL3/AMD, --parallel 4 with UD-IQ2_XXS at 256 GB (need 166), 1 on UD-Q8_K_XL / one GPU / AMD / unread sizes |

The LiveBoxParity cases: the live box's profile writes exactly the live config's 26 tuning keys at their live
values plus EP/EP_PAIRS/SLOT_DIR and nothing else (the 11 stayed-out keys asserted absent); one T4 gets the
cards' class alone; arch 80 gets no sm_75 tuning; one socket no host class; AMD no T4/split class (the host's is
the host's); EXL3 no split class; the config before's and --env's values win over the classes; --parallel given
or kept (1 included) wins over the default, lowered to nothing when the caches do not fit, capped at 4 on eight
cards; PIN_THREADS the cores capped at 32, unread cores nothing; READ_HELP the i:i+n//2 pairs.

## 5. GPU owed to the manager (nothing was run here - the cards serve other work)

1. **The parity load on the live box's hardware** (4x T4 EP, the 1214 stock setup): run the stock `--setup`, diff
   the written config against section 2's table (the 26 class keys + `--parallel 4` + EP/EP_PAIRS/SLOT_DIR), start
   the engine, and run 1/2/4-chat decode + a 32K read. The fusion/kernel-shape family and the flow trio are
   load-check-exact: greedy answers expected byte-identical vs the stock-before config. INDEX_TC_SM75 and
   ATTN_V7_T4 carry the live box's accepted answer class: judge them by KL against the reference (the DIVERGENCE
   rows' figures), not by byte-compare.
2. **The start-log lines that settle the open questions**: `prompt chunk 8192 (about N% ...)` (open question 1 -
   whether the engine's auto rule picks 8192 on this class); `DS4_READER: on` vs `off (reason)` (step 3's gate on
   a 1-conversation vs multi-conversation start); the tuning class's one setup line; the ring's `prompt ring` line
   (RING_MB=400); the LEND_SHADOW / PIN / NUMA_STAGE lines with the HOST class written.
3. **The READER flip's card behaviour**: a multi-conversation box with the reader on vs `SAGUARO_DS4_READER=0` -
   greedy byte-compare (exact with no concurrency per DIVERGENCE #2; the concurrent class is the measured gain's
   own), and the other-chat-during-a-read figure reproducing (9.9-10.5 tok/s class).
4. **`--parallel`'s default on real boxes**: a multi-GPU box now starts with --parallel min(cards, 4) - confirm
   the engine's start (the seqs, the elastic caches) and the context recommendation agree; a small-RAM box
   confirms the fit-lowering path (no --parallel written).
5. **PIN_THREADS' cores rule on a real 2-socket host** (open question 6): confirm the live box's physical core
   count is 16 (the live value's premise) or adjust the rule.
6. **The split class's wider measurement** (open question 7): FLOW_DIRECT/YOCO_FLOW/COMBINE_ROWS/BORROW/READ_HELP
   on a non-T4 multi-GPU GGUF box (the SETTINGS row's "opt-in until measured more widely").
7. **The HIP compile** if a ROCm box joins (no HIP-path code changed, but the shared TU changed).
8. **The arch tables' member A/B** (the standing arch-tables card task): the sm_75 row's candidates remain the
   manager's to measure into the table; this run's T4 class is the setup-side equivalent meanwhile.

## 6. Open questions (for the manager)

1. **--prefill-chunk**: the setup leaves it to the engine's RAM/VRAM rule (4096/8192 by the CPU lane's share).
   The live config's 8192 is what the auto is on a box whose CPU lane holds most of the experts - but that was
   never measured per box here. The start log's `prompt chunk N (about M% ...)` line on the live box's class
   settles it; if the auto picks 4096 there, the fix is `--prefill-chunk 8192` in the T4 class (or revisiting the
   engine's 40% line).
2. **SAGUARO_DS4_PREFETCH / SAGUARO_DS4_PICK_MAX** (the two answer-changing general keys, live 1 / 128): the
   plan's engine-default bar is "exact, measured", and Ken's waivers (the PREFETCH near-tie exemption, the
   PICK_MAX KL <= 0.020) were the live box's. Left unwritten. Engine defaults with wider measurement, T4-class
   members, or stay off - the manager's call.
3. **SAGUARO_DS4_ELASTIC_CONV=1 vs the auto**: the auto is on for the live box's layout (DIVERGENCE #3); the live
   config forces it. The setup keeps the engine's judgment (forcing on a box that cannot back the pools is the
   engine's refusal to make, not the setup's to pre-empt) - confirm on the parity load.
4. **SAGUARO_DS4_RESTORE_POINTS=16 / SAGUARO_DS4_REWIND=1**: exact, "gain not measured as a speed number"
   (DIVERGENCE #12 - they are behaviour answers: an edited message re-reads from a point). The plan's bar wants
   measured; left at the engine's 4/off. Engine defaults or a class - the manager's call.
5. **READ_HELP's pairing**: the i:i+n//2 rule generalises the live 0:2,1:3 (cross-half = cross-node on the live
   box's typical 2+2 layout). A NUMA-aware pairing (pci_numa per card, helper on the other node) would be
   truer to DIVERGENCE #1's "the idle card on the other NUMA node" on boxes whose cards map differently - unmeasured,
   left as the live shape.
6. **PIN_THREADS = min(cores, 32)**: the live 16 is read as that box's physical core count (2x8); unconfirmed
   from the worktree. A 24-core box would get 24 (unmeasured) - confirm or cap differently.
7. **The split class's gate is the cards', not the box's**: FLOW_DIRECT's row says "opt-in until measured more
   widely"; the class now writes it (and the trio) on every 2+ card GGUF install, NVIDIA. Section 5's item 6 is
   the measurement that would widen or narrow it.
8. **The T4 class on EXL3**: the kernel-shape keys are quant-agnostic (HEAD_COLS and ROUTER_BF16 are no-ops where
   the pack has no GGUF head / no BF16 router tensors), so the class writes for every quant on an all-sm_75 box -
   but EXL3-on-T4 was never the live config. The parity load (section 5's item 1) covers a GGUF; an EXL3 arm is
   the manager's if it matters.
9. **The CHANGELOG bullets** carry the DIVERGENCE-cited figures (the ledger itself, ref/PERF-LEDGER.md, is not in
   this tree); VERSION is untouched - the release step's, per the house rule.
10. **The arch tables stay empty**: no members added (the admission rule is the manager's card task, and the two
    sm_75 candidates are answer-changing, which the rule excludes by construction). If the manager wants the
    fusion family on by default for sm_75 after measuring it, the table row - not this run's T4 class - is where
    it lands (the class then drops its members).