# REVIEW-RESULT turn3-reuse-check - MERGE-WITH-NITS

Verdict: **MERGE-WITH-NITS**. Reviewed `git diff c1a37a255c247bbaa9e6e16edcc4534266070ef0..HEAD` (32ca3d0b2a
the read-limit fix + the REPORT commits) against PLAN-turn3-reuse-check.md and REPORT-turn3-reuse-check.md,
and - because the report's verdict is about c1a37a255 - also reviewed the underlying Mac commit
`482bf006e0..c1a37a255` claim by claim. No correctness bug found in either layer. The fix 32ca3d0b2a is
correct and pinned; every load-bearing claim in the report re-verifies (below). The nits are stale doc
comments (the report lists two; a third in the same class is missed) plus two INFOs. No code edited.

## Findings

### Correctness - none found

- The fix 32ca3d0b2a: `spread_max_checkpoints` off-bound 1 -> 2 (engines/qfn/include/strata/core/
  conversation_cache.hpp:120-123); the single non-test consumer is `session_max_ckpt_count`
  (engines/qfn/src/program/generate.cpp:410-414), whose `max(--prompt-cache, ...)` now yields 2 with
  `--prompt-cache 1`, so the reader refusals at conversation_file.cpp:950 (`in.count(n, 72,
  in.lim->max_checkpoints)`) and session_log.cpp:961-962 (`im.cks.size() > L.max_checkpoints`) accept the
  off rule's pair the writer now emits. The spread-ON branch of the formula is untouched. The pin
  (conversation_file_test.cpp:408-410) exercises the bound beside the off rule's checks. Sound.
- The Mac commit's off rule re-derived independently: `session_checkpoint_indexes` (conversation_file.cpp:
  1381-1389) writes deepest + floor sorted; `session_floor_checkpoint` (conversation_file.cpp:1414-1423)
  returns nullptr on any pin (matching `session_deepest_checkpoint`'s deepest-PINNED rule at :1402-1412 -
  with a pin present the deepest IS pinned, so the loop always hits it), one point at equal depths, and is
  order-independent (largest strictly below the deepest). `session_save_selected` (conversation_file.hpp:
  239-245) agrees item for item, which is what the RAM reclaim probes (session_save_reclaim_test's updated
  `kept`/`need_pair` checks pin it).
- The three peek readers agree on "floor = second-deepest in the file": `session_file_peek`'s two-max walk
  (conversation_file.cpp:1630-1641 - traced 200/300/100 and 100/300/200 orders by hand, floor ends
  second-largest either way), `session_log_peek`'s (session_log.cpp:1082-1105), and `peek_of`
  (session_dir.cpp:63-86). `SessionDir::match` (session_dir.cpp:861-868) tries live, deepest, floor; an
  empty floor matches nothing (`conversation_prefix` returns 0 for empty ids, conversation_cache.hpp:
  283-287), and a floor match is prefix-validated, so resuming there is correct by construction.
- The hand-off (generate.cpp:28939-28968): gated `handoff_spread <= 0 && slot_grid_buckets < 2 &&
  !sl.checks.empty() && !sl.img`, so the knobs-on branch above it is untouched. `sl` is reset
  (`sl = BSlot{}`, generate.cpp:28796) unconditionally at admission before `best` is pushed, so
  `sl.checks.front()` at :28957 is this turn's checkpoint and the begin()-insert keeps the list ascending.
  The candidate filter (`<= resume`, `< live.size()`, no imgs, stage_parts aligned, prefix of live) mirrors
  the slot settle's (generate.cpp:20748-20753); `std::equal` is safe because `< live.size()` precedes it.
  `handoff_old_point` (slot_grid.hpp:109-113) takes the deepest strictly below best_len, first-seen on
  ties; the pool and copy paths match the idiom beside them and clear pinned/msg_tail. slot_grid_test's
  five new cases pin the rule (36 checks, re-run).
- `disk_checks_of` knob-off (generate.cpp:13007-13013): the pair through `session_checkpoint_indexes(f.
  checks, 0)`; an empty chain still writes none. The session_log writer's `picks_of` (session_log.cpp:
  152-164) rides the same selection. The one new stderr line (generate.cpp:13051) is a single
  newline-terminated fprintf on the existing refusal path - no new stdout surface, no locks touched
  anywhere in the diff (the hand-off code runs on the admission thread over its own slot), so no
  interleaving or nesting risk.
- Fix-OFF / knobs-on paths: the spread-ON selection logic is byte-identical (the diff touches only the
  off branch); the three disclosed deviations all verify in the diff - (1) the spread-ON RAM-refusal
  fallback now writes the pair un-preflighted (generate.cpp:13048-13053, comment says so), (2) `match`
  tries the floor for spread-ON files too (session_dir.cpp:867), (3) an unsorted chain with spread on
  falls back to the off rule's pair (conversation_file_test.cpp:448). The report discloses all three;
  none is a correctness bug (the pair is smaller than the refused spread set; the floor is prefix-
  validated; every caller's chain is sorted).
- Disk/format compatibility re-checked against the real v1.3.9 tag (6741fa171e): its `SessionDir::match`
  is live+deepest only (its session_dir.cpp:851-856), its bound formula is the same `max(--prompt-cache,
  spread_max_checkpoints)` with off-bound 1 (its generate.cpp:407-411, conversation_cache.hpp:119-122),
  so v1.3.9 reads a new two-checkpoint file with the default `--prompt-cache 6`, ignoring the floor -
  degraded, not corrupt; the `--prompt-cache 1` downgrade corner the report notes is real and correctly
  characterised. Formats/versions unchanged; the count lives in the payload.
- Generated file: serve/qfn_engine.py is untouched in the whole range (`git diff c1a37a255..HEAD --
  serve/qfn_engine.py` empty; the only HEAD-side files are the REPORT and the fix's three). Nit 3's
  TurnReuse finding is a generated-file change correctly routed to the manager (remember at
  serve/qfn_engine.py:2700 vs `_bdone_after_eos` at :2724 - the report's ~2689/~2725 are approximate but
  the shape is as described).
- No paths outside the repo and no secrets in the diff: the code changes are pure host logic; the tests
  write under their own test dirs as before.

### Nits (not fixed - none blocks merge)

1. conversation_file.hpp:220: "an unsorted chain falls back to the deepest-only choice" is stale - the
   fallback is the off rule's pair (the report's nit 1; the test's own label at conversation_file_test.
   cpp:448 says "the off rule's choice"). Verified.
2. session_save_reclaim.hpp:17: "the deepest one, or with SAGUARO_CKPT_SPREAD on the spread set" is stale
   (off = the pair). Verified - the report's nit 2.
3. (missed by the report, same class) session_log.cpp:150-151: `picks_of`'s comment "the file's deepest
   one, or with SAGUARO_CKPT_SPREAD on the spread set" is stale the same way - the Mac commit updated the
   twin comment at conversation_file.cpp:850-852 but not this one.
4. conversation_file.hpp:214: "On (the default)" contradicts the actual default (SAGUARO_CKPT_SPREAD
   unset -> 0, conversation_cache.hpp:75-81; generate.cpp:20732 says "off by default"). Pre-existing at
   482bf006e0, but the Mac commit rewrote this very comment block around it and left the wrong half.

### INFOs

- generate.cpp:28892/28980-28991: the new knob-off hand-off branch does not increment `grid_copied`, so
  the "with N grid checkpoint(s)" admission log and the takeover note omit its single copy. Cosmetic;
  the knobs-on path counts as before.
- session_dir.cpp:76-86 (`peek_of`): on a PINNED spread-ON file, `floor` becomes the deepest selected
  checkpoint strictly below the deepest PINNED one - a non-pinned resume candidate the writer's off rule
  would suppress. Harmless (prefix-validated like all floor matches), but it is a knob-on nuance beyond
  what disclosed deviation 2 describes; worth one clause in the report if it is ever amended.

## Verification performed (this review, CPU-only)

- `ninja -C scratch/build-qfn-cuda` on the five named test targets: "no work to do" - the binaries
  postdate the fix (built 04:07, fix sources 04:05-04:06), so the runs below exercise HEAD.
- The plan's named tests, one at a time, `CUDA_VISIBLE_DEVICES=` empty - every count reproduces the
  report exactly: conversation_file_test 278 (the fix's pin included), session_dir_test 193,
  session_log_test 86, session_save_reclaim_test 132, slot_grid_test 36. All PASS.
- The report's ctest summary re-checked against its logs: scratch/ctest.log ends "71% tests passed, 82
  tests failed out of 278" - consistent with its 168+28/82 breakdown; scratch/ctest-failed.log present.
  The 82-failure classification (78 device, ple_parity's missing GGUF, platform_memory_test's 8 MiB
  RLIMIT_MEMLOCK, pool_cores/pool_tasks topology) matches the report's claims; neither pool test binary
  compiles a changed file, as stated.
- `which hipcc`: nothing - the report's "no ROCm on this box" holds. `tools/check_hip_compat.py` re-run:
  rc 0, as claimed.
- The report's constraints: PLAN-turn3-reuse-check.md and REVIEW-BRIEF.md untracked (git ls-files shows
  only REPORT-turn3-reuse-check.md tracked, force-added as the house rule describes); worktree clean
  before this review; serve/qfn_engine.py untouched.

## Owed to the manager (GPU - listed, not run here)

Per the report's sections 5-6, unchanged by this review: the production cmake builds on mangonel (4x T4)
and mortar; the HIP syntax/compile check on a ROCm box (tools/hip_syntax_check.py or hipcc on
generate.cpp + the five changed files); the 78 device tests from the ctest run via the normal card
suite; and the parklast 3-turn card check (t3 reused tokens + TTFT before/after against the Mac's
0/34.16 s -> 13164/2.58 s, with the "ckpt_use kind=disk sub=first" line).

## Constraints observed

Read-only review: no code edited, no GPU (the five test runs carried CUDA_VISIBLE_DEVICES= empty; the
ninja run compiled nothing), no engine, no nvidia-smi. Stayed inside the worktree, relative paths only,
no cd, no git stash, no sub-agents, no questions asked. REVIEW-RESULT.md is the only file written and
committed (force-added past the shared info/exclude, the house way); no attribution lines.