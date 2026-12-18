# REVIEW-RESULT - docs-speeds-refresh

MERGE-WITH-NITS

Review of `git diff 71b8f7b5ca9b632c6e0138979977bf583a57e535..HEAD` (4beb66062e the docs change, 7d4ccffb01 the
REPORT) against PLAN-docs-speeds-refresh.md and REPORT-docs-speeds-refresh.md. Docs only: the diff touches
docs/SPEEDS.md, docs/RELEASE-CHECKS.md and the REPORT - no code, no test, no generated file. Every figure and every
"missing from the sources" claim below was re-read first-hand from the cited line, not taken on the REPORT's word.

## Plan conformance (binding)

The PLAN names no PLAN-UPDATE or RCA as binding, and no such file exists for this task (root listing checked).
Its three numbered items and its REPORT line, each done (commit) or missing:

1. "Update each existing row where a newer measured figure exists (state the release in the <sub> line as today)":
   - 2x T4 - DONE (4beb66062e; docs/SPEEDS.md:9). Cell now **86-94** / 1535-1635, releases stated (v1.3.9 and
     1.3.10-rc5 decode, v1.3.10 read). Re-verified: ref/workqueue-speed-lines.md:28 ("decode 86-94 tok/s, ~99% VRAM
     hit after a 27.8K read"), ref/issue-18-comments.md:42 (ksanislo 2026-12-16T19:16, "Both held 86 to 94 tok/s"),
     ref/issue-27.md:4 and the table at ref/issue-27.md:49-55 (12K 1,535-1,635; 24K 1,835 / 48K 2,030 / 96K 2,159;
     3.8K 1,142; setup v1.3.10, layer split 22, parallel 2, MTP drafting, experts 100% resident at ref/issue-27.md:10-14).
     The 721 tok/s figure correctly not used: it is the stale-b/a bug the issue describes (ref/issue-27.md:4), and the
     #27 fix (prefill-pipe-stale + explore, 3ba2fdd68c / f6440d9915) is in 1.3.11 (CHANGELOG bullet e4843fb966), so
     the REPORT's "fixed for 1.3.11" checks out against the repo history.
   - RX 9070 XT - DONE PER THE PLAN'S OWN CONDITION ("only if a measured figure exists"); condition verified FALSE,
     so leaving the cell is compliant, not a deferral. Verified: the last mortar Qwen4 figures are the 12-15 beta
     batches (ref/CARD-BATCHES.md:451-454 card-1215c base 105.1/127.4/5072, :463-465 card-1215d base
     103.3/130.4/5052, :483 card-1215e base 104.4/127.1/5051 - all pre-headless switch-verification A/Bs), the
     post-12-16 mortar card runs are still owed (ref/CARD-BATCHES.md:546-547, "CB0 card runs ~40 min/host
     mangonel/Paul GPU1/mortar - manager"), and ref/workqueue-speed-lines.md (all 34 lines, ending 12-18 06:56)
     carries no post-12-16 mortar Qwen4 line. Cell unchanged (docs/SPEEDS.md:11, still 113.0 / 108.6 + 4438); the
     REPORT asks for the figure (REPORT open question 2).
   - P40 1x - DONE (4beb66062e; docs/SPEEDS.md:12). Cell now **84.0** / 917, sub line names v1.3.9, the expert-group
     kernel and "the v1.3.10 P40 default". Re-verified: ref/issue-16-comments.md:71 (1-card UD-Q4_K_XL on = 84.0;
     off arm 75.0), :78 (8.7K read 917), :79 (35.5K read 935); one-card arm = CUDA0 alone, 9,230 experts in
     17.96 GiB, rest from RAM at :83 and :169 (second card switched off); default-on-sm_61-in-1.3.10 at :396
     (ksanislo 2026-12-15T16:22); MTP head at ref/issue-16.md:6 and ref/issue-16-comments.md:60.
   - P40 2x - DONE (4beb66062e; docs/SPEEDS.md:13). Cell now the three #16 entries. Re-verified: UD-Q4_K_XL
     87.0 / 1409 / 35.5K 1530 and Q8_0 79.2 / 1349 / 35.5K 1512 at ref/issue-16-comments.md:71,78,79 (off arms
     70.0/1392/1539 and 58.3/1343/1495 as the REPORT states); UD-Q6_K 87.0 / 1395 / 35.5K 1524 at ref/issue-16.md:27,34,35
     (issue body, first patch version; off arm 76.2/1333/1487); the cross-patch comparability claim checks out -
     "The Q5_K and Q6_K kernels did not change: their SASS is the same as in the first version" at
     ref/issue-16-comments.md:64.
   - Apple M2 Max - DONE PER THE PLAN'S OWN FALLBACK ("ask in your REPORT if missing"); the figure is verified
     MISSING, so asking is the only compliant action (the plan also forbids estimates: "every figure is MEASURED
     and cites its source"). Verified: ref/workqueue-speed-lines.md has 34 lines and no 41.7 - the nearest Mac lines
     are the 12-17 production switch "37.8 tok/s" (:33, a switch note, no read figure) and the 12-18 rc3 soak "decode
     slow 9.7 tok/s" (:34); a grep of all of ref/ for "41.7" finds only 41.7K-token reads (ref/issue-4-comments.md:710,712,736,750
     and ref/issue-16-comments.md:378), no tok/s figure. Cell unchanged (docs/SPEEDS.md:15); REPORT open question 1 asks.
2. "Add rows/cells only for hardware with a measured run. An older figure that a newer one replaces moves to
   BENCHMARKS.md (its history), not deleted." - DONE (4beb66062e). No rows or cells added: the only candidates
   (RX 9070 XT, Mac, 4x T4 Qwen4) have no measured figure - the 4x T4 cell stays empty pending its owed
   `mangonel --bench` run (ref/CARD-BATCHES.md:9). Replaced figures verified present in the history, none deleted:
   docs/BENCHMARKS.md:38 (97.9 (90.9-106.6) / 1020 / 1423, 2x T4 v1.3.1, #6), :39 (55.0 (50.3-58.3) / 656 / 708 and
   `--prefill-pipe 500`: 738 / 984, 2x P40 v1.3.1, #4), :52 (70.0 (63.4-75.8) / 857 / 990, P40 v1.3.2-rc1).
3. "docs/RELEASING.md (or the release checklist the repo has - find it): add 'refresh docs/SPEEDS.md from the
   release's card results' as a step." - DONE (4beb66062e; docs/RELEASE-CHECKS.md:347-349). docs/RELEASING.md does
   not exist (verified: ls docs/); the repo's checklist is docs/RELEASE-CHECKS.md; step 5 lands in "How a release
   uses it" after the post-release golden capture and carries the plan's rules (measured figures only, release and
   issue/PR named in the sub line, replaced figures moved to docs/BENCHMARKS.md not deleted, credited to the reporter).
- REPORT line ("each changed cell, old -> new, its source. Commit on the task branch.") - DONE (7d4ccffb01): every
  changed cell carries old -> new with file+line sources, committed on the task branch as the plan directs.

No required item is missing or deferred: the two cells left unchanged are unchanged exactly where the plan's own
conditioning ("only if a measured figure exists" / "ask in your REPORT if missing") says to leave them, and both
conditions were verified false against the sources first-hand. Per the brief, a genuinely missing or deferred item
would be FIX-FIRST; these are not.

## Findings by severity

### FIX-FIRST

None.

### Nits

- N1 (docs/SPEEDS.md:12): the 1x P40 row is labelled "32 GB RAM" but its Qwen4 cell now carries figures from
  StrikeDeader's 256 GB DDR3 box (ref/issue-16-comments.md:408, :417), whose one-card arm spills the rest of the
  experts to system RAM (ref/issue-16-comments.md:83) - a 32 GB machine could not hold that spill. The deviation is
  disclosed in the cell sub line and the footnote (docs/SPEEDS.md:29-33) and the plan directs it ("P40 1x/2x (#16's
  ... runs)"), and the REPORT flags it itself (REPORT note under "Tesla P40 (1x, 32 GB RAM) row"); the row label now
  misdescribes the cell's machine, so a reader skimming only the row could over-read the figure. Consider a row-label
  note (the 2x row's "256 GB RAM" label happens to match #16's box, ref/issue-16-comments.md:408).
- N2 (REPORT-docs-speeds-refresh.md:132-134, open question 5): stale as written - "the 2x P40 '256 GB RAM' row
  (docs/SPEEDS.md:13) links #4" is no longer true after this very change: the row's Qwen4 cell now cites #16 and no
  #4 link remains anywhere in docs/SPEEDS.md (grep checked). The pre-existing 256-vs-200 GB label mismatch the note
  describes (docs/BENCHMARKS.md:39 gives #4's machine as 200 GB) is resolved for the Qwen4 column by the refresh.
  Report text only; no doc effect.
- N3 (REPORT-docs-speeds-refresh.md:85): the "41.7" grep citation lists ref/issue-4-comments.md:710,736,750 but the
  same grep also matches ref/issue-4-comments.md:712 and ref/issue-16-comments.md:378 - both 41.7K-token reads, so
  the claim ("only unrelated 41.7K-token reads", no 41.7 tok/s figure) holds; the citation is just incomplete.
- N4 (docs/SPEEDS.md:9): the 2x T4 cell's "MTP drafting" descriptor is explicit for #27's setup (ref/issue-27.md:12)
  but #18's sources do not state the decode repro's drafting config - ref/issue-18.md is silent and ksanislo's repro
  used "a fresh setup with the same settings as yours" (ref/issue-18-comments.md:42), MrPopyk's config never being
  posted (ref/workqueue-speed-lines.md:28: "need his config + load lines"). The descriptor is inherited from #27 and
  the production default on the same pairing; harmless, but it is the one cell descriptor not pinned by its own cited
  source.
- N5 (manager; tools/test_repo_tidy.py:12,16): test_no_task_files_tracked fails on this branch - the plan-mandated
  REPORT commit ("Commit on the task branch", PLAN-docs-speeds-refresh.md:20) puts a file matching the TASK regex in
  the tree, and the base tree carried no task files (rc4 e75d98ac94 "task files removed"; git ls-tree of 71b8f7b5ca
  checked). The test itself is untouched and not weakened; the test's own message ("drop them at the merge") and the
  rel-1311-checks / int-1311d review precedents make this the house pattern, not a regression. Drop
  REPORT-docs-speeds-refresh.md at the merge.
- N6 (observation; docs/SPEEDS.md:57 points at docs/BENCHMARKS.md as "Every measured row"): the new #16/#27 community
  runs are cited from the cells but given no detail rows in BENCHMARKS.md. The coder flagged this judgment call
  (REPORT-docs-speeds-refresh.md:97-101) and asks; plan step 2 does not require detail rows (it binds preserving
  replaced figures, which is met), so this is the manager's call, consistent with the file's community-cell convention.

## Checks the brief requires

- Correctness bugs: none found. Every figure in the three changed cells was re-read from the cited ref/ line (all
  match, file:line above); no estimate and no new "~" entered (the 86-94 / 1535-1635 ranges are measured ranges, the
  plan's "~" ban untouched); releases are stated in every changed sub line as the plan requires; the table format is
  kept - every model row still has its 9 cells (re-counted, docs/SPEEDS.md:8-15); the footnote's method notes match
  the sources (decode repro not the three-answer --bench median, 12K not 8K, one code chat not the median, 8.7K not
  8K, machine 170 W / E5-2697 v2 / 256 GB DDR3 / ECC off at ref/issue-16.md:7, ref/issue-16-comments.md:408,417);
  the new issue links use the file's existing https://github.com/ksanislo/saguaro/issues/<n> form.
- Behaviour with the feature OFF unchanged (byte-identical paths): N/A - the diff contains no code
  (git diff --name-status: docs/RELEASE-CHECKS.md, docs/SPEEDS.md, REPORT only).
- Locks / threads / stdout interleaving: N/A - no code in the diff.
- Generated file: serve/qfn_engine.py is not in the diff; the source+generator rule is moot and honoured.
- Tests that really exercise the change: the PLAN names no test module ("Docs only: no code, no card time"), and the
  run constraint allows running only plan-named modules, so none was run. Static verification instead of the two
  modules that read the changed docs: tools/test_docs_new_engines.py reads docs/SPEEDS.md but pins only the untouched
  "~" cells and Hy4/Inkling text, and its link test skips "://" targets (tools/test_docs_new_engines.py:111), so the
  new issue links are outside it; tools/test_rename_upstream.py's M1FromV1178 pins two specific
  docs/RELEASE-CHECKS.md lines (tools/test_rename_upstream.py:331-332) that the step-5 insertion
  (docs/RELEASE-CHECKS.md:347-349) does not touch, and the added lines carry no rename-rule pattern (no MAYA_/STRATA_
  env name, no include/ path, no quoted log prefix, no upstream program name - checked against
  tools/saguaro/rename_rules.py:31-72).
- A test changed from "answered" to "refused/fails", or a weakened assertion: none - no test file is in the diff.
  The one test whose status changes on the branch (N5) changes because of the plan-mandated report commit, not any
  test edit.
- No paths outside the repo, no secrets: the diff's added lines carry only repo-relative paths and github.com issue
  URLs; a grep of the full diff for /tmp, /opt, /data, /home and key-like strings finds nothing.
- GPU: nothing was built or run - no CUDA/HIP test binary, no engine, no nvidia-smi. There are no GPU tests to defer
  for this task (the REPORT's claim, agreed); the manager's GPU list is unchanged by this branch.
- Commits: 4beb66062e and 7d4ccffb01 carry no Co-Authored-By / Claude-Session / Assisted-by trailers (checked); the
  REPORT's "force-added by name past the shared info/exclude" claim checks out (the shared exclude carries
  REPORT-docs-speeds-refresh.md at line 1847, git check-ignore --no-index rc 0).

## For the manager

1. The two open questions the REPORT asks stand and are the only things outstanding on this task: the Mac's 12-18
   v1.3.11 A/B figure (solo 41.7 tok/s) and any post-headless mortar Qwen4 figure. Both cells stay as they are until
   a measured figure arrives; sending the figures gets the cells updated (the REPORT offers to apply them).
2. N5: drop REPORT-docs-speeds-refresh.md at the merge per house pattern (test_no_task_files_tracked goes green
   again once the task files are out of the tree).
3. N6: decide whether #16/#27 want detail rows in docs/BENCHMARKS.md; the cells are correct and sourced either way.

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md and tools/review_lint.py are absent from this worktree - verified).