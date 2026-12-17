# REVIEW-RESULT - int-1311b: the 1.3.11-rc1 integration (int-1311a + setup-peer-device-mismatch)

MERGE-WITH-NITS

Reviewed `git diff 264f6ecf4b029730777b20205a70aacab01f4fe8..HEAD` (HEAD `bc098bcf74`; the merge `211fe52d47`
plus the report commit) against PLAN-int-1311b.md and REPORT-int-1311b.md. Read-only: this file is the only
artifact written; no code edited. Every claim below was re-verified first-hand against the tree and the git
history, not from the report's memory. No GPU touched (no engine, no CUDA/HIP test binary, no `nvidia-smi`).

## Plan conformance (binding)

PLAN-int-1311b.md is short and names no PLAN-UPDATE / RCA. Its required items, each marked done (commit) or
missing:

1. **Scripted merge of int-1311a (base) + setup-peer-device-mismatch** - DONE. Merge `211fe52d47` has both
   `264f6ecf4b` (int-1311a) and `1aebd21068` (peer) as parents; `git merge-base --is-ancestor` confirms both are
   ancestors of HEAD. The merge is ten files, +606/-6 (`git show 211fe52d47 --stat`); the reviewed diff is those
   ten plus the report commit's REPORT-int-1311b.md (+144) = 11 files, +750/-6.
2. **The CPU checks** (MERGE-STATUS.md's script checks) - DONE. The script's two FAILs (serve-tests, tools-tests)
   were re-run at HEAD by me (below): serve 2060 OK, tools 2984 with exactly the disclosed seven issues. The
   script's six passes (configure, build, ctest, check_hip_compat, check_pre75, env-switch-table) I did not re-run:
   configure/build/ctest are build-side (off-limits for this CPU-only, no-GPU review - ctest can run card binaries),
   and the three CPU script checks ran on the post-merge tree whose code the only later commit (a report .md)
   leaves unchanged, so re-running them is redundant - the same reasoning REPORT-int-1311b.md:32-34 gives.
3. **A conflict is resolved keeping both sides' intent** - DONE. CHANGELOG.md was the only conflicted file. The
   `### Saguaro 1.3.11 (unreleased)` section carries nine distinct bullets (int-1311a's eight + the peer-device
   one, no duplicates), and `git diff 1aebd21068 HEAD -- CHANGELOG.md` is +238/-0 - the peer branch's whole
   CHANGELOG content is in HEAD. The other three files the combined diff touches (docs/SETTINGS.md, saguaro.py,
   tools/test_setup_qwen4.py) are byte-identical to a clean `git merge-file` auto-merge (verified for each), so
   they carry both sides' changes with no manual edit. No conflict markers in any tracked file.
4. **A failed check is fixed only if it comes from this merge; a check that also fails on int-1311a is listed, not
   fixed** - DONE, and the rule was applied correctly. The script's serve-tests (errors=2) and tools-tests
   (failures=8, errors=2) failures: the five new against int-1311a's disclosed seven are timing/signal assertions
   (a 15 s subprocess wait; Ctrl+C/SIGINT handling) under full-suite load; the merge's diff touches none of those
   four modules or anything under serve/, and each passes on an individual re-run at HEAD (I re-ran both full
   suites - the three tools timing flakes pass; serve is green). The seven tools issues are int-1311a's disclosed
   state. The coder changed no code, per the rule. I concur: nothing in the merge causes any failure.
5. **REPORT-int-1311b.md (untracked: do not commit it into the tree)** - DONE, with a disclosed deviation. The
   report exists and is committed (`bc098bcf74`, force-added past the shared info/exclude). The plan's literal
   "do not commit" note was therefore not followed, but the report discloses this (REPORT-int-1311b.md:88-90),
   attributes it to "the manager's live instruction", and notes both prior integration reports went the same way;
   the dispatching instructions for this run likewise contemplate the report being committed. This is a completed
   item with a manager-authorised deviation from a housekeeping note - not a missing or deferred required item -
   so it does not trigger FIX-FIRST. Flagged here for the manager to confirm.

No required item is missing or deferred; no test was changed from answering to refusing/failing and no assertion
was weakened (the test-module diffs are purely additive - a new PeerTier class each - plus one cosmetic comment
realignment, nit N3). Hence not FIX-FIRST.

## Findings by severity

### Nits (none blocks the merge)

- **N1 - the report's combined-diff evidence is inaccurate (REPORT-int-1311b.md:15).** The report says "The only
  conflict was CHANGELOG.md (the merge's combined diff `-c` shows it alone)". `git show 211fe52d47 -c` actually
  shows four files - CHANGELOG.md, docs/SETTINGS.md, saguaro.py, tools/test_setup_qwen4.py - because the combined
  diff lists every file whose result differs from all parents, i.e. every file both parents touched (and
  `git show 211fe52d47 --cc` shows none). The substantive conclusion (CHANGELOG was the only conflict) is correct
  and I verified it by the stronger method: the other three files are byte-identical to clean `git merge-file`
  auto-merges. The cited evidence is just the wrong tool for the claim; a reader reproducing it would be misled.
- **N2 - the report's tracked-task-file count is stale at HEAD (REPORT-int-1311b.md:83-84).** The report says
  `test_no_task_files_tracked` "now lists four tracked task files" and names four. At HEAD the test lists five:
  FIX-REPORT.md, REPORT-int-1311a.md, REPORT-int-1311b.md, REPORT-setup-peer-device-mismatch.md, REVIEW-RESULT.md
  (re-run output, scratch/review/tools-tests-review.log). The report's own file (REPORT-int-1311b.md) was
  committed at 05:20:34, after the re-run that produced the count (its log is stamped 05:07:14), so the report's
  "four" was true when written and is stale at HEAD. The release owner acting on this enumeration should drop
  five files, not four. Harmless (the drop is the release owner's assigned action either way) but worth stating.
- **N3 - an unrelated one-space comment realignment (tools/test_setup_qfn.py:3319).** The diff shifts the
  `#  not a need)` continuation comment of an unrelated ModelsPage assertion one space right, breaking its
  alignment with the three lines above it. Cosmetic, no behaviour effect, and not part of the peer feature - it
  looks like an editing artefact that rode along with the PeerTier addition.

### Observations (not findings; nothing to fix in this merge)

- **O1 - `ref/` is absent in this tree (1.3.10).** The code comment and test docstrings cite the measured pair's
  provenance as `ref/paul-layer-split-run.log` vs `ref/paul-peer-device-run.log` (tools/qfn_fit.py:532;
  tools/test_qfn_fit.py:672; tools/test_setup_qwen4.py:1814; tools/test_setup_qfn.py:3327), and the docs carry the
  same measured figures without the log filenames (docs/SETTINGS.md:2591, docs/TUNING.md:87). Those log files are
  not in the tree, so the +39-44 % figures are citations of external card runs, not tree-verifiable - and the two
  loader errors (test_glm_oracle, test_shards) are the pre-existing/disclosed consequence of `ref/` being absent.
  This is inherited from the peer branch (which disclosed it) and is not a merge defect.
- **O2 - MERGE-STATUS.md (untracked script artifact, not the coder's, not in the diff) records the base wrong.**
  It says "base refs/heads/saguaro/q1-int-1311a = 211fe52d47", but `211fe52d47` is the merge commit; the base is
  `264f6ecf4b` (as REPORT-int-1311b.md:3 correctly states). A script typo that could confuse the release owner
  reading MERGE-STATUS.md; noted only so it is not mistaken for the integration's base.

## What I verified first-hand (correctness, feature-OFF, locks/threads, generated files)

- **Merge integrity.** Both parents ancestors of HEAD; CHANGELOG the only conflict and resolved keeping both sides
  (nine distinct bullets, +238/-0 against the peer); the other three combined-diff files byte-identical to clean
  auto-merges; no conflict markers (`git grep "^<<<<<<< "` clean).
- **Feature-OFF is byte-identical.** In saguaro.py both writers gate the rule and, when it does not fire, take the
  original path: write_config_qfn keeps `lay` untouched and `"gpu": [g["index"] for g in pc["gpus"]]`
  (saguaro.py:11661-11669, 11800); write_config_qwen4 takes `else: split = Q4F.layer_split(m, cards)` with `cards`
  unreordered (saguaro.py:12490-12512). The new keys are conditional no-ops when off (`**({"gpu_order": ...} if
  peer is not None else {})`, saguaro.py:11801/12618; `--peer-device` only under `if peer is not None`,
  saguaro.py:11714/12564). The gate conditions are pure reads (peer_pair / peer_holds / qfn_expert_shape /
  `.exists()`), so evaluating them has no side effect. `tools/qfn_fit.py` is purely additive (no `-` lines: the new
  PEER_MISMATCH / PEER_MIN_EXPERT_GIB / peer_pair / peer_holds / split_args_out are new, existing functions are
  untouched), so no existing caller changes. The only config-key difference for a pre-1.3.11 config is the new
  `"no_peer"` key, which cannot exist in one (it is a 1.3.11 key). The equal-card byte-identical split path is
  pinned by test_two_p40s_keep_the_layer_split in both writer test modules.
- **Peer wiring is consistent (no correctness bug).** qfn: `lay = QF.plan(pc["gpus"], ...)` (saguaro.py:11620) and
  the gate uses the same `pc["gpus"]` (`len == 2` and `lay["layer_split"]`, saguaro.py:11661-11663), so the rule
  prices the same two cards the split was computed from. qwen4: on fire, `cards = [big, small]` and `split = None`
  (saguaro.py:12505-12506). I checked the one subtle interaction - `fitted = Q4F.fit(..., [vram of cards], ...)`
  (saguaro.py:12540) is computed with the reordered cards and is still read at saguaro.py:12588 (`par`) and
  :12595 (`give_room_mib`) when the peer fires - and confirmed `Q4F.fit` is order-independent here: it truncates
  with `[:max_cards]` and then uses only `min`, `sum` and `len` (tools/qwen4_fit.py:324-347), and the peer gate
  implies `max_cards >= 2` (a single-card model yields `len(cards) == 1`, failing `len(cards) > 1`), so both cards
  survive and `fitted["where"]` / `expert_room_gib` are unchanged by the reorder. `par` is left untouched, as the
  report's open question 5 says it is deliberately.
- **Locks / threads / stdout.** The merge adds no lock, no thread and no concurrency - the peer rule is synchronous
  setup code with one more `ok()` line. No nested acquire of a non-reentrant lock (no locks at all), no stdout
  interleaving beyond the normal single-threaded setup print.
- **Generated files.** `serve/qfn_engine.py` and `VERSION` (1.3.10) are byte-identical to the base (empty diff),
  and the merge touches zero files under serve/, engines/, runtime/, metal/ or tools/saguaro/ (0 paths). The
  generator rule (engines/qfn/serve/server.py + tools/saguaro/extract_qfn_engine.py) is moot: neither exists in
  this tree (the generator was deleted; serve/qfn_engine.py is the source) and neither is touched. I did not edit
  serve/qfn_engine.py.
- **Tests really exercise the change.** The 18 PeerTier tests are not tautological: tools/test_qfn_fit.py's
  PeerTier drives peer_pair / peer_holds / split_args_out directly (both card orders, the 60 % threshold corner,
  the 1.0 GiB floor corner, 1/3+/unread cards, the split-arg drop), and tools/test_setup_qwen4.py /
  tools/test_setup_qfn.py's PeerTier run `maya.write_config_qwen4` / `maya.write_config_qfn` end to end and assert
  the written config (gpu order [big, small], `"gpu_order": "as_given"`, no `layer_split`, `--peer-device 1` beside
  `--expert-profile` / `--expert-cache`, no split args or SPLIT_ENV, Pascal tuning kept, `"no_peer"` forced back and
  kept, and the equal-card / T4+P40 / three-card / AMD / no-profile paths keeping the split byte for byte). All 18
  pass (below).
- **No paths outside the repo, no secrets.** The added code/doc lines carry no absolute out-of-repo path
  (/data, /home, /opt, /tmp, Windows drive), no secret-like string, and no new SAGUARO_* env var (the
  SAGUARO_Q8_SM60 / SAGUARO_NO_LARGEPAGES the tests assert are pre-existing Pascal-tuning keys).

## Tests I ran (CPU-only, plan-named, one at a time; logs under scratch/review/)

Using `/opt/llm/saguaro/.venv/bin/python` (3.13.5). No GPU: no engine, no CUDA/HIP test binary, no `nvidia-smi`.

- In-memory `compile()` of saguaro.py, tools/qfn_fit.py, tools/test_qfn_fit.py, tools/test_setup_qfn.py,
  tools/test_setup_qwen4.py - all compile clean (the auto-merge introduced no syntax break).
- `tools.test_qfn_fit` - Ran 64, OK.
- `tools.test_setup_qwen4` - Ran 119, OK (the peer branch had 118; int-1311a's net +1 test in this module accounts
  for the difference post-merge).
- `tools.test_setup_qfn` - Ran 223, OK (skipped=1).
- `tools.test_qfn_fit.PeerTier tools.test_setup_qwen4.PeerTier tools.test_setup_qfn.PeerTier` - Ran 18, OK (the
  merge's new tests, explicitly).
- **tools-tests** - `python -m unittest discover -s tools -p "test_*.py"` (docs/RELEASE-CHECKS.md:141): Ran 2984,
  FAILED (failures=5, errors=2, skipped=33), rc=1 - exactly int-1311a's disclosed seven (ERROR test_glm_oracle and
  test_shards, ModuleNotFoundError with `ref/` absent; FAIL test_no_unmapped_route_families; the three
  test_rename_upstream.RealTree worktree checks; FAIL test_no_task_files_tracked). No PeerTier or other new
  failure; the script run's three timing flakes (test_p40_sweep_disk ctrl-C, test_setup_tui x2) pass here. The
  `FAIL: the on arm's mean KL ...` line is the ds4_w4a8 harness's own output, not a unittest failure. Log
  scratch/review/tools-tests-review.log.
- **serve-tests** - `python -m unittest discover -s serve -p "test_*.py" -t .` (docs/RELEASE-CHECKS.md:141): Ran
  2060, OK (skipped=24), rc=0, zero FAIL/ERROR lines - green, confirming the report's claim. (The merge touches no
  serve/ file, so this re-confirms int-1311a's server; the six serve test modules that `import saguaro as maya` do
  not invoke the peer rule or either config writer - verified: none references write_config_qwen4 /
  write_config_qfn / peer_pair / --peer-device / no_peer.) Log scratch/review/serve-tests-review.log.

## GPU tests left to the manager (none run here - no GPU touched)

This merge is setup Python only - no engine C++ change - so it adds no new build or card check beyond the peer
branch's own list, which stands (REPORT-int-1311b.md:92-108; REPORT-setup-peer-device-mismatch.md):

1. Paul's box (Tesla P40 24 GB + GTX 1080 8 GB, Qwen4 UD-Q4_K_XL) through the stock setup: the peer tier written
   (the one plain line why, `gpu [1, 0]`, `"gpu_order": "as_given"`, `--peer-device 1` beside `--expert-profile`,
   no `--layer-split` / `--trim-stage-weights` / `--prefill-pipe`) and the bench landing near the peer arm's
   numbers (reads 1071/1084/1019, decode 64.6/59.8).
2. A 2x P40 box (or any equal pair): the setup still writes the "22" split with the split's env and args, byte for
   byte as 1.3.10 - no peer keys anywhere.
3. `"no_peer": true` on a mismatched box: the split comes back and a setup again keeps the key.
4. Qwen3.8-Flash-Next on a mismatched pair (if a box has one): the same rule fires in `write_config_qfn`.
5. Session saves under a peer: on Paul's box, confirm the engine's one `--session-dir off: does not support
   --peer-device` line is what shows, and that the owner accepts conversations not persisting across restarts.

int-1311a's owed card/real-box lists are unchanged by this merge and stand as written.

## Rules checked

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md and tools/review_lint.py are absent from this worktree - no plans/ or ref/ directory, and the 34 tracked *spec* files are speculative-decoding C++ sources, not a project SPEC; the merge is setup Python - saguaro.py's two-writer peer-tier rule, qfn_fit.py's peer_pair / peer_holds / split_args_out, their tests and docs - touching no SPEC rule surface).

## Reviewer compliance

Read-only except this file (no code edited, serve/qfn_engine.py untouched); stayed inside the worktree (relative
paths only; the one absolute path used is `/opt/llm/saguaro/.venv/bin/python`; the shared info/exclude under
/data/llm/maya was never read or listed); no `cd` / `cd ..`, no `git stash`, no `pkill -f` / `pgrep -f`; no
sub-agents; no questions asked; scratch only under scratch/ (this review's logs in scratch/review/); only the
plan-named suites run (serve-tests, tools-tests), one at a time, plus the feature's three modules and the 18
PeerTier tests; no test weakened; named-path commit of REVIEW-RESULT.md only (no `git add -A`); no Co-Authored-By /
Claude-Session / Assisted-by lines; no GPU touched.