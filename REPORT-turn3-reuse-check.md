# REPORT turn3-reuse-check - review + CUDA build of the Mac's SHARED fix (c1a37a255)

Plan: ./PLAN-turn3-reuse-check.md, run step by step, no GPU touched. Base c1a37a255 (one commit off
482bf006e0), its note ./ref/mac-note-0321.md. Two commits from this run: the fix 32ca3d0b2a (plan
step 4's "fix only real bugs") and this report. Steps 1-3 changed no committed files (the review's
findings are this report and the one fix); nothing else was owed a commit.

## 1. Verdict on c1a37a255: MERGE - one real edge-case bug found and fixed here (32ca3d0b2a), nits listed below

### Correctness - sound

- The off rule (session_checkpoint_indexes / session_save_selected / session_floor_checkpoint,
  conversation_file.cpp:1358-1423 + the header inline): the deepest checkpoint (the pin rule unchanged -
  any pinned checkpoint and the file keeps the deepest PINNED one alone, as before) plus the floor, the
  next deepest below it; equal depths are one point; an empty chain writes none. session_save_selected
  agrees with the index vector item for item (pinned by conversation_file_test's new loop), and
  session_save_reclaim's probe uses the same predicate, so the RAM reclaim keeps exactly the pair.
- The three peek readers agree on what "floor" means (the second-largest checkpoint in the file,
  order-independent): session_file_peek (conversation_file.cpp:1630-1639, two-max walk),
  session_log_peek (session_log.cpp:1082-1096, same walk over the ids arrays), peek_of
  (session_dir.cpp:76-85, over session_checkpoint_indexes of the written image - spread_keep always
  keeps the newest two, so the second-deepest comes out under either knob setting).
- SessionDir::match (session_dir.cpp:861-868) tries live, deepest, floor; an empty floor matches
  nothing (conversation_prefix returns 0 for empty ids, conversation_cache.hpp:286), and a floor match
  requires the floor's ids AND image keys to be an exact prefix of the incoming prompt - the checkpoint's
  state is valid at exactly those tokens, so resuming there is correct by construction. This is the
  mechanism the whole fix rests on, and it holds.
- The hand-off (generate.cpp:28939-28969): candidate filter mirrors the slot settle's
  (ids <= resume, prefix of live, no images, stage_parts aligned; slot_grid_settle's own filter at
  generate.cpp:20745-20750 is the same rule), handoff_old_point (slot_grid.hpp:109-114) takes the
  deepest strictly shallower than this turn's checkpoint (sl.checks.front() - sl is a fresh BSlot
  carrying only `best` at that point, so the begin() insert keeps the list ascending), the ckpt_pool
  path matches the existing copy idiom beside it. Gated on handoff_spread <= 0 && slot_grid_buckets < 2:
  the knobs-on branch above it is byte-identical.
- disk_checks_of knob-off (generate.cpp:13007-13013): the off rule's pair through
  session_checkpoint_indexes(f.checks, 0); an empty chain still writes none; the session_log writer's
  picks_of (session_log.cpp:152-164) rides the same selection, so log files carry the pair too.

### Knob-on paths - unchanged, with three disclosed deviations

1. disk_checks_of's spread-ON RAM-refusal fallback (generate.cpp:13048-13053) now writes the pair
   instead of the deepest alone. The comment says so ("better than no file at all"), but it is a
   knob-on behaviour change: under extreme RAM pressure the un-preflighted fallback is two checkpoints
   where the old one was one. Judged acceptable (the refused spread set is far larger than the pair);
   disclosed.
2. SessionPeek::floor is filled and match tries it for spread-ON files too (the spread set's
   second-deepest becomes a new match candidate). Safe by the prefix rule above and strictly reduces
   re-reads, but it is a knob-on behaviour change the plan's "knob-off paths only" note does not
   mention. Judged safe; disclosed.
3. An unsorted chain with spread on falls back to the off rule's pair (was: deepest alone). Every
   caller's chain is sorted (the header says so); the header's own doc line is stale about it (nit 1).

Everything else knobs-on is untouched: spread_keep, session_save_selected's spread branch, the
hand-off's knobs-on copy, slot_grid_settle, the session writers' spread picks.

### Disk / format compatibility (1.3.9 / 1.3.10 both ways)

- The file formats are unchanged (magic, versions 1/2/3; the checkpoint COUNT lives in the payload),
  so a new two-checkpoint file parses in an older build's reader. Checked against the real v1.3.9 tag:
  its cap is the same max(--prompt-cache, spread bound) (generate.cpp:407) with the off bound 1, so
  the default --prompt-cache 6 accepts two, and its SessionDir::match reads live+deepest only
  (session_dir.cpp:851-856) - the floor is ignored: degraded to the old behaviour, no corruption. (The
  v1.3.10-beta tag predates the fix's base; the formula is unchanged from v1.3.9 to this tree's base.)
  An old one-checkpoint file reads in the new build with floor empty. Session logs: same count
  semantics, version 3 unchanged.
- The one rough edge: an older build run with --prompt-cache 1 (cap 1) refuses the new two-checkpoint
  files and drops them at folder open - the downgrade corner of the same bug class as the fix below.
  Rare config; no corruption; noted, not chased.

### Cost of the extra checkpoint

- Host RAM, not VRAM: a ConvCheckpoint is the host-side GDN/PLE state vectors; the hand-off adds one
  per slot conversation (exactly what the settle rule already keeps - the hand-off used to drop it),
  and a session file grows by one checkpoint on the knob-off path. No steady-state VRAM addition.
- Mac-measured (note): turn saves 233 -> 242 MiB, session folder 3.2 -> 3.3 GB for that workload; the
  ~118 MB-per-checkpoint figure in slot_grid.hpp is the Qwen3.8-Flash-Next geometry - at Qwen4-35B-A3B
  the pair costs ~9 MiB per save there. Card boxes should read their own geometry's numbers off the
  card check below.

## 2. The real bug found and fixed: 32ca3d0b2a

spread_max_checkpoints (conversation_cache.hpp:120) still answered 1 with the spread rule off, and
session_max_ckpt_count (generate.cpp:408) takes max(--prompt-cache, it). With --session-dir and
--prompt-cache 1 the read limits' max_checkpoints is 1, while a slot's save now writes the pair (a
slot's chain carries both whatever --prompt-cache bounds a RAM chain at - the trim at
generate.cpp:14214 bounds the MAIN session's chain only; the settle/hand-off rules give a slot two).
Every such file was refused by this build's own reader (conversation_file.cpp:950, session_log.cpp:962)
and dropped at folder open: the conversations silently lose their disk reuse. Fixed: the bound is 2
with the rule off (comment says why), session_max_ckpt_count's comment follows, conversation_file_test
pins the bound beside the off rule's checks. Files: engines/qfn/include/strata/core/conversation_cache.hpp,
engines/qfn/src/program/generate.cpp, engines/qfn/src/core/conversation_file_test.cpp.

## 3. CUDA build (plan step 2) - rc 0

- engines/qfn configured DIRECTLY (the plan's "build the QFN engine"): new build dir
  scratch/build-qfn-cuda, Ninja, Release, -DCMAKE_CUDA_COMPILER=/usr/local/cuda-13.1/bin/nvcc,
  -DCMAKE_CUDA_ARCHITECTURES=75 (explicit - no native GPU detection), -DSAGUARO_ENABLE_CUDA=ON,
  -DSAGUARO_BUILD_TESTS=ON, -DSAGUARO_BUILD_CONVERSATION_TESTS=ON. ggml fetched at the pinned
  3cf03257f (third_party/ggml/VERSION.txt). First build: 787/787 targets, saguaro-qfn linked, rc 0;
  the .cu kernels went through nvcc sm_75 (353 compile lines in scratch/build.log). generate.cpp
  compiles in the CUDA configuration (the strata target) - the Mac note's "CUDA/HIP need a compile on
  a card box" is discharged for CUDA. After the fix: incremental rebuild 82/82 rc 0
  (scratch/build2.log), no new warnings (the two conversation_file.cpp -Wmissing-field-initializers
  lines are on untouched lines, pre-existing).

## 4. Tests (CPU-only; CUDA_VISIBLE_DEVICES= empty on every run - no GPU use, no engine run)

The commit's named tests, one at a time (scratch/build-qfn-cuda):

| test | result | checks |
|---|---|---|
| conversation_file_test | PASS | 277 at the reviewed commit, 278 with the fix's pin (the Mac's 274 + the Linux-only RLIMIT block) |
| session_dir_test | PASS | 193 (matches the commit) |
| session_log_test | PASS | 86 (matches) |
| session_save_reclaim_test | PASS | 132 (matches) |
| slot_grid_test | PASS | 36 (matches) |
| conversation_cache_test | PASS | 4864 (matches) |
| turn_save_test | PASS | 150 (matches) |

The rest of ctest (278 tests total, the five named excluded, -j 8, logs scratch/ctest.log +
scratch/ctest-failed.log): 168 passed, 28 skipped, 82 failed (ctest's "71% passed" counts the skips as
non-failures). Every failure classified:

- 78 device tests ("no CUDA-capable device is detected" / cudaMalloc / "device allocation failed" -
  every *_parity, the benches, cuda_device_selftest, hc_persist_*, prefill_mmq_*, qwen4_quant_exact,
  host_graph_launch_test, ...): no card on this build box (and none may be used here). OWED to the
  manager's card suite - none of them touches code this commit changed beyond linking it.
- ple_parity: the model GGUF fixture is missing on this box ("../../Q2_0/Qwen3.8-Flash-Next-GSQ-RCO-
  Q2_0-00002-of-00002.gguf (cannot open)") - the pre-existing fixture gap docs/DGX_SPARK_BUILD.md
  records ("ple_parity needs the maintainer's fixtures").
- platform_memory_test: lock_resident's mlock hits this box's 8 MiB RLIMIT_MEMLOCK (ulimit -l = 8192
  verified) - the pre-existing failure the int-1310b report documents ("pre-existing line + limit").
- pool_cores_test: fails on this machine's NUMA topology (2 nodes, 40 logical processors; "the workers
  sit on the topology's cores, in its order"). pool_tasks_test: times out standalone (its 180 s
  property) on this machine. Both are the CPU pool's topology behaviour here; NEITHER binary compiles
  any file the commit touches (pool_cores_test.cpp / pool_tasks_test.cpp + strata_kernels_cpu, whose
  source list contains none of the 11 changed files) - provably unrelated to the commit, though whether
  they also fail at the base commit on THIS box was not re-proven by a base rebuild.

## 5. HIP (plan step 3) - no hipcc on this box, stated per the plan

`which hipcc` finds nothing and tools/hip_syntax_check.py needs a ROCm install (--rocm), which this box
does not have: the syntax/compile check of generate.cpp and the changed files with HIP flags is NOT
done here - it is owed to a box with ROCm (listed for the manager below). The CPU-only source check
that needs no ROCm was run: tools/check_hip_compat.py rc 0 at this HEAD (every CUDA name the HIP build
compiles has a mapping; the changed files add no CUDA calls - the new code is plain host C++).

## 6. Card check for the manager (plan step 4; mangonel 4x T4 and mortar)

1. Builds: the production cmake line on the card boxes (my build was a direct engines/qfn configure in
   scratch/ - the manager's own build still stands); the HIP syntax/compile check where ROCm exists
   (tools/hip_syntax_check.py, or the box's hipcc on generate.cpp + the five changed files).
2. The parklast shape from the Mac note, on both boxes: 3 turns, the client keeps reasoning_content
   only on its last assistant message, more other conversations between turns than slots (so the
   conversation goes to disk), temp 0, greedy. Before/after t3: reused tokens + TTFT. Mac expectation
   to beat toward: t3 0 reused + 13513 read, TTFT 34.16 s -> 13164 reused + 349 read, TTFT 2.58 s with
   the "ckpt_use kind=disk sub=first" line; t2 unchanged; the in-slot shapes (noreason/reason/
   lastreason) identical counts; the parklast t3 ANSWER differs from base as expected (it now resumes
   instead of re-reading - greedy output follows the resume point, the note's third answer at 13168).
3. The 78 device tests above fall out of the manager's normal card suite run; nothing commit-specific
   beyond 1-2.

## 7. Nits (listed, not fixed - the plan fixes only real bugs)

1. conversation_file.hpp:219-221: "an unsorted chain falls back to the deepest-only choice" is stale -
   the fallback is now the off rule's pair (conversation_file_test's own label says "the off rule's
   choice").
2. session_save_reclaim.hpp:16-18: "the deepest one, or with SAGUARO_CKPT_SPREAD on the spread set" is
   stale (off = the pair).
3. The Mac note's NOT FIXED finding stands for the manager: serve/qfn_engine.py's TurnReuse.remember
   sits after the BDONE line in generate_batched (~2689); when the consumer stops at EOS the
   _bdone_after_eos path (~2725) never remembers, so the reply splice never fires. Changing it changes
   prompts/answers, and serve/qfn_engine.py is generated (edit engines/qfn/serve/server.py + run
   tools/saguaro/extract_qfn_engine.py) - left untouched here.

## 8. Open questions

1. The downgrade corner (section 1): an OLDER build with --prompt-cache 1 drops the new two-checkpoint
   files. Acceptable as-is, or worth a note in the release notes?
2. Deviation 2 (match tries the floor for spread-ON files too): judged safe and beneficial; should the
   docs (docs/SETTINGS.md's SAGUARO_CKPT_SPREAD row or DESIGN's Q11 note) say the floor match applies
   under both knob settings?
3. pool_cores_test / pool_tasks_test on this build box: environmental per the analysis in section 4,
   but no base rebuild was run here to prove they fail identically at 482bf006e0. If the manager wants
   that pinned, it is a base-build + two-test run.
4. CHANGELOG/VERSION: neither the reviewed commit nor this run touches them (the integration step's
   job, per the house pattern) - flagged so it is not lost.

## 9. Constraints observed

No GPU use anywhere: builds are nvcc compiles only (explicit -DCMAKE_CUDA_ARCHITECTURES=75, no native
detection), every test run carried CUDA_VISIBLE_DEVICES= (empty), no engine started, no nvidia-smi.
Stayed inside the worktree (relative paths only, no git stash, no git add -A, no sub-agents, no
questions asked; one relative `cd scratch/build-qfn-cuda` inside a single command to run the test
binaries directly for their check counts, every other command from the worktree root); scratch/ holds
every build dir and log (gitignored). serve/qfn_engine.py untouched.
Commits named-paths, no attribution lines. PLAN file stays untracked per the house rule; this REPORT
is force-added past the shared info/exclude that names it, the house way.