# REPORT-docs-speeds-refresh

PLAN-docs-speeds-refresh.md carried out on `saguaro/q1-docs-speeds-refresh` (base `rel-1311-final` = v1.3.11).
Docs only: no code, no card time, nothing built or run on a GPU. Commit `4beb66062e` holds the doc changes; this
report is committed after it. Every figure below was read out of `./ref/` at the cited file and line - no estimates.

## Changed cells (docs/SPEEDS.md, all in the Qwen4-35B-A3B column)

### 1. 2x Tesla T4 row

- Old: **97.9** / 1423 - `UD-Q4_K_XL, drafting, v1.3.1 (#6)` (a `--bench` run: three-answer median, 8K read).
- New: **86-94** / 1535-1635 - `UD-Q4_K_XL, MTP drafting, every expert in VRAM: decode on fresh v1.3.9 and
  1.3.10-rc5 setups (#18); the read is a 12K prompt, not 8K, v1.3.10 (#27)`.
- Write source: our own #18 repro on two of the T4s (gpu 0,1), ksanislo 2026-12-16 - `ref/workqueue-speed-lines.md:28`
  ("NO repro on rc5 or fresh 1.3.9 (both 100% experts resident at load, 5632+4608 slots like his 1.3.7; decode 86-94
  tok/s, ~99% VRAM hit after a 27.8K read)") and `ref/issue-18-comments.md:42` (ksanislo 2026-12-16T19:16: "Both held
  86 to 94 tok/s, with about 99% of the expert lookups served from VRAM, even after a 28K token prompt").
- Read source: #27, glook9001 ("Rebbe Confused Prefill"), 2x Tesla T4, v1.3.10, layer split 22, parallel 2, MTP
  drafting, experts 100% resident - `ref/issue-27.md:4` and the table at `ref/issue-27.md:49-55`: after the
  prefill-pipe auto re-fit, 12K reads 1,535-1,635 tok/s (24K 1,835, 48K 2,030, 96K 2,159; 3.8K 1,142). The 721
  tok/s in the same issue is the stale-b/a bug the report describes, fixed for 1.3.11.
- Method note: the writing is a decode repro range, not the three-answer `--bench` median, and the reading is a 12K
  prompt, not 8K. Both are stated in the cell's sub line and in the file's footnote. No newer `--bench` run of this
  pairing exists in the sources - MrPopyk's 1.3.9 report was the faulty-setup one (#18) and his 1.3.7 figure (89
  tok/s, `ref/issue-18-comments.md:6`) is his own VM, older, and decode-only.
- The replaced 97.9/1423 stays in docs/BENCHMARKS.md:38 (with its range 90.9-106.6).

### 2. Tesla P40 (1x, 32 GB RAM) row

- Old: **70.0** / 990 - `UD-Q4_K_XL, drafting, v1.3.2-rc1` (Paul's own `--bench` run).
- New: **84.0** / 917 - `UD-Q4_K_XL, MTP drafting, one card, measured on v1.3.9 with the expert-group kernel on (the
  v1.3.10 P40 default) (#16, StrikeDeader); 8.7K read (35.5K: 935)`.
- Source: #16, StrikeDeader 2026-12-15T06:23 (`ref/issue-16-comments.md:56-79`), v1.3.9 (`6741fa171`), 2x Tesla P40
  at a 170 W cap, 2x E5-2697 v2, 256 GB DDR3, Proxmox LXC, ECC off; the one-card arm is CUDA0 alone with the second
  card switched off (`ref/issue-16-comments.md:83`, `:169`), expert cache 9,230 experts in 17.96 GiB, the rest in
  system RAM. `SAGUARO_SM61_EXPERT_GRP=1`: code 84.0 (`:71`), 8.7K read 917 (`:78`), 35.5K read 935 (`:79`). The
  switch became the sm_61 default in 1.3.10 (`ref/issue-16-comments.md:396`, ksanislo 2026-12-15T16:22), so the
  on-arm is what v1.3.10/v1.3.11 run by default.
- The replaced 70.0/990 stays in docs/BENCHMARKS.md:52 (with its range 63.4-75.8).
- Note: per the plan ("P40 1x/2x (#16's ... runs)") this cell is now a community figure from StrikeDeader's 256 GB
  box under a row labelled 32 GB RAM; the cell sub line and the footnote credit the reporter and the machine, the
  way the file's other issue-linked cells do.

### 3. 2x Tesla P40 (256 GB RAM) row

- Old: **55.0** / 704 - `Q8_0, drafting, v1.3.1 (#4); 984 reading with --prefill-pipe 500`.
- New: three entries, all `SAGUARO_SM61_EXPERT_GRP` on (the v1.3.10 default), measured on v1.3.9, #16/StrikeDeader,
  both cards, 8.7K reads (35.5K in the sub lines):
  - UD-Q4_K_XL: **87.0** / 1409 (35.5K: 1530) - `ref/issue-16-comments.md:71,78,79` (second patch version, run
    twice, off arm 70.0 / 1392 / 1539).
  - UD-Q6_K: **87.0** / 1395 (35.5K: 1524) - `ref/issue-16.md:27,34,35` (the issue body, first patch version; off
    arm 76.2 / 1333 / 1487). The Q5_K/Q6_K kernels are unchanged between the two patch versions
    (`ref/issue-16-comments.md:64`), so the run series is comparable.
  - Q8_0: **79.2** / 1349 (35.5K: 1512) - `ref/issue-16-comments.md:71,78,79` (off arm 58.3 / 1343 / 1495).
- Method note: the writing is one code chat (each prompt sent twice), not the three-answer median, and the reading is
  an 8.7K prompt, not 8K - stated in the cell sub lines and the footnote; the 35.5K figures are in #16.
- The replaced 55.0/704 and the 984 `--prefill-pipe 500` figure stay in docs/BENCHMARKS.md:39.

### Footnote (docs/SPEEDS.md:24-33)

- Removed "the one-P40 cell and" from the sentence calling the one-P40 cell a v1.3.2-rc1 `--bench` run - no longer
  true after the cell above changed; the RX 9070 XT older entry keeps that description.
- Added: the 2x T4 cell's method (decode repro, 12K read) and the two P40 cells' method and machine (StrikeDeader's
  box, 170 W cap, ECC off, expert-group kernel on, one code chat, 8.7K read), with the issue links.

## Cells not changed, and why

### RX 9070 XT (row 11)

The plan conditions this on a measured figure existing after the 12-16 headless switch ("the desktop VRAM reserve is
gone - only if a measured figure exists"). None exists in the sources: the last mortar Qwen4 numbers are the 12-15
beta A/B batches - card-1215c base 105.1/127.4/5072 (`ref/CARD-BATCHES.md:451-454`), card-1215d base
103.3/130.4/5052 (`:463-465`), card-1215e base 104.4/127.1/5051 (`:483`) - all pre-headless and switch-verification
runs, not release figures. The post-12-16 mortar card runs were still owed as of 12-16 (`ref/CARD-BATCHES.md:546`,
"p25-remap-bench: CB0 card runs ~40 min/host mangonel/Paul GPU1/mortar - manager"). The cell stays at 113.0 (beta
engine) / 108.6 (v1.3.2-rc1, 4438 read). **If a post-headless mortar figure exists elsewhere, send it and the cell
gets the update; otherwise this stands until the owed card run lands.**

### Apple M2 Max (row 15)

The plan names "the Mac agent's 12-18 A/B: solo 41.7 tok/s on v1.3.11 - in workqueue-speed-lines.md / ask in your
REPORT if missing". **It is missing.** `ref/workqueue-speed-lines.md` (all 34 lines, ending 12-18 06:56) has no 41.7;
the nearest Mac lines are the 12-17 production switch "Mac on UD-Q4_K_XL (13:16, keyed 51, 37.8 tok/s)"
(`:33`, a switch note, no read figure) and the 12-18 rc3 soak "decode slow 9.7 tok/s (arena gave way, no grow-back)"
(`:34`). A grep of all of `ref/` for "41.7" finds only unrelated 41.7K-token reads (`ref/issue-4-comments.md:710,736,750`).
The cell keeps its two entries (UD-IQ3_XXS 62.0/635; streamed UD-Q4_K_XL 17.2/317, v1.3.4-rc2). **Send the 12-18 A/B
figures (solo and read) or confirm the cell stays, and I will apply it.**

## docs/BENCHMARKS.md (plan step 2)

No edits were needed. Every figure the refresh replaces is already in the history table, verified line by line:

- 97.9 (90.9-106.6) / 1020 / 1423 - docs/BENCHMARKS.md:38 (2x T4, v1.3.1, #6).
- 55.0 (50.3-58.3) / 656 / 708, `--prefill-pipe 500`: 738 / 984 - docs/BENCHMARKS.md:39 (2x P40, v1.3.1, #4).
- 70.0 (63.4-75.8) / 857 / 990 - docs/BENCHMARKS.md:52 (P40, v1.3.2-rc1).

No new rows or cells were added: the RX 9070 XT and Mac updates have no measured figures (above), and the 4x T4
Qwen4 cell stays empty pending its owed `mangonel --bench` run (`ref/CARD-BATCHES.md:9`). Judgment call to flag: the
plan's step 2 only directs that replaced figures be preserved in BENCHMARKS.md, which they are; the new community
runs (#16, #27) are cited from the cells per the file's community-cell convention rather than given detail rows
there. If detail rows for them are wanted (the way #4/#6/#10-#12 have rows), say so and they will be added.

## docs/RELEASE-CHECKS.md (plan step 3)

There is no docs/RELEASING.md (checked `ls docs/` and `git ls-files`); the repo's release checklist is
docs/RELEASE-CHECKS.md. Its "How a release uses it" list gains step 5, after the post-release golden capture:
refresh `docs/SPEEDS.md` from the release's card results - update cells where the gate's/nightly's numbers are
newer, name the release and the issue/PR in the sub line, move replaced figures to `docs/BENCHMARKS.md`, measured
figures only, credited to the reporter.

## Verification

- Docs-only: the plan names no test modules, so none were run; nothing was built and no GPU, engine or
  `nvidia-smi` command was touched. There are no GPU tests to defer for this task.
- docs/SPEEDS.md's table structure checked: every row of the model table still has its 9 cells (10 pipes).
- Every figure in the changed cells was read back against the cited `ref/` lines listed above; the issue links use
  the file's existing `https://github.com/ksanislo/saguaro/issues/<n>` form.

## Open questions / notes for the manager

1. The Mac's 12-18 v1.3.11 A/B figure (41.7 solo) is absent from the sources - the plan's "ask" item. The M2 Max
   cell is unchanged until it arrives.
2. RX 9070 XT: no post-headless measured figure exists in the sources, so the plan's condition was not met and the
   cell is unchanged.
3. Considered and not used, for the record: Paul's own newer P40 numbers - the #25 batch of 12-17
   (`ref/workqueue-speed-lines.md:31`: Q4 solo on 67.9 / off 63.7, 8K reads ~1020-1045) is one our own batch notes
   call not repeatable on a single P40 with the RAM tier ("+1..6 %, same size as on-vs-on2 spread"), and the
   card-1215c batches (`ref/CARD-BATCHES.md:446-449,459-461`) are beta switch-verification A/Bs. The plan names
   #16, which is what the cells use.
4. The 2x T4 cell pairs our decode repro (#18) with a community 12K read (#27) - the only newer measured figures
   that exist for that pairing; the sub line and footnote state both sources and both method deviations.
5. Pre-existing, untouched (out of scope): the 2x P40 "256 GB RAM" row (docs/SPEEDS.md:13) links #4, whose machine
   docs/BENCHMARKS.md:39 and ref/issue-4.md describe as 200 GB; the row labels and the #1 citation were left as they
   are.

## Commits

- `4beb66062e` - docs-speeds-refresh: the SPEEDS.md cell + footnote refresh and the RELEASE-CHECKS.md step 5.
- This report, committed next (force-added by name past the shared info/exclude, the house pattern).