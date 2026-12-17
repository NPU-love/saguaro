VERDICT: MERGE-WITH-NITS

Second-round review of `git diff ec13d46d15155dadac13b73e718f3690a7d214e3..HEAD` (16 commits: the item's five,
the first review d7312b092a, the nine fix commits 5675f56ebd..d092eefd59d, and the FIX-REPORT d6ad6e9cc8) against
PLAN-p3-vision-scale-server.md, REPORT-p3-vision-scale-server.md and FIX-REPORT.md. Read-only: no code edited,
nothing committed but this file. CPU-only, unattended: the plan's two named test modules re-run one at a time with
TMPDIR=scratch (test_vision_scale_server 31 OK / 3.3 s, test_vision_elastic 25 OK / 5.1 s - both match the
FIX-REPORT's final counts); no GPU, no engine, no nvidia-smi, no sub-agents, relative paths only.

The first review's FIX-FIRST trigger (goal 1 not met on the QFN elastic encoder, H1) and M1 (the loan read from the
raw config) are both genuinely fixed, with tests that exercise the fixed paths; all seven nits are fixed too. What
remains is two cosmetic/edge observations, recorded below - none blocks the merge.

## First-round findings - verification

### H1 (the QFN elastic encoder did not scale pictures) - FIXED, verified (5675f56ebd)

- `scale_elastic_vision` (serve/server.py:3621-3630) stamps the tower maximum onto the elastic reader as its
  `max_pixels` - the config's explicit `max_pixels`, else the reader's own image-token limit
  (`QE.Vision.max_tokens`, set in its `__init__` from `token_limit`, serve/qfn_engine.py:3570, :3585-3593) on the
  28x28 grid - and initialises `last_picture_wh`. `start_qfn` calls it exactly where it builds `QE.Vision` for
  `"elastic": true` (serve/server.py:12482-12485). `QE.Vision` carries no `max_pixels` attribute of its own
  (grep over serve/qfn_engine.py: none), so the stamp collides with nothing.
- `Service._vision_encode_image` (serve/server.py:4904-4916) scales through the one helper
  (`vision_scale.scale_to_tower`) and hands bytes to `QE.Vision.encode` (which takes `str | bytes`,
  serve/qfn_engine.py:3847-3850; `load`/`normalize` are staticmethods, :3752, :3804 - the calls are valid). The
  second `normalize` inside `encode` is a pass-through for the PNG `scale_to_tower` emits (:3806-3809). The call
  site is the one image-encode site in the encode region (serve/server.py:7285; grep finds no other
  `self.vision.encode(` - images all go through `_vision_encode_image`).
- No double scaling and no reach on the other families: serve/server.py's `Vision` passes the isinstance check
  (it scales inside its own encode, serve/server.py:3340); ds4/hy4/mm3 are `ENGINE_VISION` and take the separate
  branch at serve/server.py:7206-7219, never reaching `_vision_encode_image` (and their `max_pixels` lives on the
  `Geometry` dataclass, not the reader - serve/mm3_vision.py:32, serve/hy4_vision.py:26). An elastic reader with
  limit 0 gets `tower_max_pixels` -> None -> pass-through (serve/vision_scale.py:36, :73-74), as everywhere.
- The finding's second symptom is fixed with it: `picture_wh` on the elastic path is the picture the reader was
  given, not always `(0, 0)`.
- The test the review asked for is there: `ElasticReaderScales` (serve/test_vision_scale_server.py:128-201) - the
  budget stamped at the start (explicit wins; else 256*28*28), and `prepare` handing the REAL `QE.Vision` a
  2000x2000 picture whose captured ENC bytes are inside the 256-token budget with `last_picture_wh` matching.
  Re-run here: OK.
- The review's first fix direction was correctly declined: serve/qfn_engine.py must not be hand-edited, and its
  sanctioned edit path does not exist in this tree (verified: `tools/saguaro/extract_qfn_engine.py` and
  `engines/qfn/serve/server.py` are both absent; qfn_engine.py's header line 3 says it is the source). The
  `Service.prepare` alternative the review offered is what was taken. serve/qfn_engine.py is untouched over the
  whole diff range (the file is not in `git diff --name-only ec13d46..HEAD`).
- The REPORT's misidentified wiring claim is corrected (REPORT-p3-vision-scale-server.md:25-34 now names both
  encoders accurately; the MEM-13 rule check names the elastic wiring, :152-155).

### M1 (the loan read from the RAW vision config) - FIXED, verified (3c10aee84b)

- The argv site now reads vision_plan's normalized `vcfg` (serve/server.py:13048), whose `max_tokens` is the cap
  the on-demand measurement chose and stored the peak under (serve/server.py:3520 re-stamp); the svc setup reads
  `vcfg or cfg.get("vision") or None` (serve/server.py:13172), with `vcfg` initialized `None` before the kind
  branches (serve/server.py:13021) so the batch/QFN path keeps the raw config - correct there, since start_qfn
  runs no vision_plan and its own loan read (serve/server.py:12498) uses the same raw config and the same
  `(gpu_list(cfg) or [0])[0]`, so the engine's argv loan and the svc's loan/peak key name the very same entry.
- The test pins the reading both sites now do (serve/test_vision_scale_server.py:257-274): a mocked footprint
  choosing 2048, the entry stored under the chosen cap - the raw config finds nothing (the bug, pinned), the
  normalized one finds 1800 MiB, `--vision-loan-mib 1800`, and the svc's peak key names the same entry. Running
  main() itself needs a server start; that is the manager's small-card batch below. Acceptable: the two call
  sites are one-line reads of the function the test exercises.

### N1-N7 - all FIXED, verified

- N1 (d63b635995): a created entry carries `total` = the raised peak (serve/server.py:3659), passing
  `vision_footprint`'s validity check (serve/server.py:3548); the create test pins bytes AND total
  (serve/test_vision_scale_server.py:241-249).
- N2 (70b5678710): `vision_raise_peak` returns the peak the entry holds (`int | None`, serve/server.py:3642-3666);
  `vision_overrun` reports it as `new_peak_mib` (serve/server.py:3706-3708); `_vision_overrun`'s assignment can no
  longer land the in-memory peak below the stored one (serve/server.py:4969-4970). Two tests pin it
  (serve/test_vision_scale_server.py:250-255, the LoanPlan raise test, and ServiceOverrun's
  test_the_in_memory_peak_moves_to_the_stored_one_and_never_drifts_below_it at :477-491). A truthy int keeps the
  old `assertTrue` callers holding.
- N3 (d33e129419): the counters are incremented under `status_lock` - the very lock `prometheus()` copies them
  under (serve/server.py:4964-4968 vs :7014-7016). Nesting checked by hand: `status_lock` is a plain
  `threading.Lock` (serve/server.py:4401); the only production caller of `_vision_overrun` is the prepare trigger
  (serve/server.py:7306), inside `_turn` (the FIFO - not status_lock), `_vision_enc` (a separate Lock, :4432) and
  `_vision_active` (the encoder's own RLock for server.py's `Vision.active`, serve/server.py:3263-3271; QE.Vision
  carries no `active`, so the region yields lock-free); `_vision_used_mib`'s `telemetry.snapshot()` takes
  telemetry's own lock (serve/telemetry.py:1229-1233) and runs before the status_lock block; the VOVER send, the
  logs and the file write are all outside it. No nested acquire of the non-reentrant lock.
- N4 (62d9917c96): `prepare` resets `last_picture_wh` at the start of the encode region for every encoder that
  carries the attribute (serve/server.py:7276-7278); a video-only turn logs `(0, 0)` - honest. Test
  `VideoTurnPictureWh` (serve/test_vision_scale_server.py:524-548).
- N5 (8e412866bb): `scaled_size` falls back to the unsnapped size when no snapped size fits (serve/vision_scale.py:60-63);
  `w*h = width*height*beta^2 = max_pixels` and `int()` truncates, so the fallback stays inside the budget. Test
  (serve/test_vision_scale_server.py:74-78). The production callers pass no grid, so this is the function's own
  contract, tested.
- N6 (9053b06f33): serve/vision_scale.py now ends with a newline (verified with `tail -c 1`). But see nit 1 below.
- N7 (d092eefd59d): the fake `Reader` carries the encoder's process (pid 4242) and the new test
  (serve/test_vision_scale_server.py:502-517) gives the Service a telemetry snapshot listing that pid at 1400 MiB:
  the in-prepare trigger fires on its own - VOVER 400, the counter, the peak raised to 1400, the encoder still
  running. Services without telemetry still read nothing (`_vision_used_mib` returns None, serve/server.py:4936-4946),
  so the other tests' trigger stays a no-op as before. Re-run here: the test passes.

## New findings (nits only)

1. **The trailing-newline rationale of N6 was wrong, and two of the item's files still lack the EOF newline**:
   serve/test_vision_scale_server.py (EOF, after `unittest.main()`) and REPORT-p3-vision-scale-server.md (EOF)
   both end without one at HEAD (verified with `tail -c 1 | od -c`; both were already so at d7312b092a, so
   9053b06f33's "the tree's only file without one among the item's files" was inaccurate). Cosmetic - git and
   every editor treat it as a change on the next touch of those files; worth folding into any follow-up commit.
2. **The elastic scaling budget and the loan key's cap can disagree on their defaults** (observation, safe
   direction, no action needed to merge): `scale_elastic_vision` budgets at the reader's own token limit
   (serve/server.py:3628-3629 <- serve/qfn_engine.py:3585-3593: the config's `max_tokens`, else GPU 1024 /
   CPU 300), while the loan key's cap is `vision_max_cap`'s (serve/server.py:3586-3589: the config's
   `max_tokens`, else 4096). An elastic config that names no `max_tokens` therefore scales at the 1024-token
   budget but looks the peak up under cap 4096: if a cap-4096 entry exists the loan over-plans the true worst
   case (conservative - the planner counts more than the scaled encoder can use), and if none exists there is no
   loan (the overrun check stays gated off, serve/server.py:7303, while scaling still bounds - the pre-existing
   batch-path design the M1 fix documents). A config that names `max_tokens` - the normal way an elastic reader
   is set - makes both agree exactly. Listed for the manager's elastic batch below; not a safety hole (the loan
   is never under the scaled worst case).

## Verified clean (the brief's checklist, re-run over the full range)

- **Correctness of what is there:** the overrun decision is unchanged from the first review's clean verdict
  (serve/server.py:3669-3717: log + count + VOVER excess + raise-only-up, `> 2x` flagged without a raise -
  exactly 2x is not flagged, serve/server.py:3698, VOVER failure swallowed, :3712-3717). The M1/N2 edits touch
  only the loan's config source and the raise's return value; `vision_cache_key` is still the byte-identical
  builder (serve/server.py:3576-3583, untouched in the fix range). `_vision_used_mib` still reads the encoder
  pid's device bytes from the Monitor snapshot (serve/server.py:4929-4946; shape `{int(pid): bytes}`,
  serve/telemetry.py:1166-1168).
- **Feature OFF byte-identical:** no vision config -> `vcfg`/`vcfg_run` None, `vision_loan_args` -> `[]`
  (serve/server.py:3613-3618), both engine argvs unchanged (serve/server.py:12498, :13048-13050), the prepare
  trigger gated off (serve/server.py:7303), no reader stamped (serve/server.py:12482 only under `"elastic": true`).
  A vision config with no stored peak -> argv unchanged, trigger off. `Vision.encode` with `max_pixels=None`
  passes the bytes through untouched, cache key exactly as before (serve/vision_scale.py:73-74,
  serve/server.py:3340-3342). `_vision_encode_image` passes the source untouched for server.py's `Vision`
  (isinstance) and for any reader without a budget (serve/server.py:4912-4913). The batch-path `vcfg_run`
  expression is equivalent to the old `cfg.get("vision") or None` when `vcfg` is None (serve/server.py:13172).
  The two Prometheus rows are additive (serve/server.py:7014-7021). (Scaling itself is unconditional for configs
  that name a budget - that is goal 1, not a regression, as in the first review.)
- **Locks / threads / stdout:** no nested acquire of a non-reentrant lock anywhere on the new paths (N3 verified
  by hand above); `_vision_vover` is fire-and-forget and never waits (serve/server.py:4918-4927); the VOVER
  adapter never blocks (serve/server.py:12658-12664); every new log line is a single `print(..., flush=True)`
  line in the house `[saguaro]` style (serve/server.py:3699-3705) - no stdout interleaving risk beyond what the
  codebase already has. The `last_picture_wh` reset sits inside the same encode region as the encodes it guards
  (serve/server.py:7276-7286).
- **Generated file:** serve/qfn_engine.py is untouched over the whole range (not in
  `git diff --name-only ec13d46..HEAD`); the fix range's pathspec diff over it is empty. The extract-tool rule
  had nothing to bite: the generator and the engines-side source do not exist in this tree (verified absent),
  and qfn_engine.py's header says it is the source. The H1 fix rides entirely in serve/server.py, the review's
  own alternative.
- **Tests really exercise the change:** the new tests capture the bytes the REAL `QE.Vision` encoder process is
  handed and assert they are inside the budget (serve/test_vision_scale_server.py:162-201); the M1 test pins the
  bug and the fix at the reading level; the N7 test fires the in-prepare trigger end-to-end through `prepare`;
  the N2/N4/N5 tests pin their exact cases. No test was changed from answered to refused; no assertion weakened
  (the only pre-existing test touched is the N1 create test, which was STRENGTHENED with the total pin,
  serve/test_vision_scale_server.py:241-249; test_vision_elastic.py is untouched over the whole range and
  re-ran 25 OK here). 31 tests in the module, all passing.
- **No web page change** (the plan's "Don't") - no html/js in the diff. **No paths outside the repo, no secrets**
  in the added code (the diff scanned for keys/tokens/absolute user paths: none; vision-memory.json sits beside
  the run config, serve/server.py:13174; tests use `tempfile`).
- **Commits:** one commit per fix as FIX-REPORT maps them (5675f56ebd H1, 3c10aee84b M1, d63b635995 N1,
  70b5678710 N2, d33e129419 N3, 62d9917c96 N4, 8e412866bb N5, 9053b06f33 N6, d092eefd59d N7, d6ad6e9cc8 the
  FIX-REPORT); named-path commits, no `git add -A`; no Co-Authored-By / Claude-Session / Assisted-by trailers
  (checked with `git log --format` over the range: none). The worktree is clean; the coder's scratch files are
  git-ignored.

## Plan conformance

The plan names no PLAN-UPDATE or RCA as binding. Its references live under ref/ in this worktree (ref/SPEC-saguaro.md
MEM-12/MEM-13, ref/DECISIONS.md D-026/D-031, ref/ARCH-saguaro.md 5.8/9, ref/P3-BREAKDOWN.md Q12).

| # | Required item (plan) | Status |
|---|---|---|
| 1 | Before an encode, scale every picture to the tower's maximum input; one helper used by every family's preprocessor; Qwen4/QFN tower first | DONE - the one helper is serve/vision_scale.py (72ba1d3ea3); serve/server.py's `Vision` scales inside its encode (:3340, b5fc8aae76); the QFN elastic reader is covered by `scale_elastic_vision` (serve/server.py:3621, :12485) + `Service._vision_encode_image` (:4904, :7285) through the same helper (5675f56ebd, the first review's H1); ds4/hy4/mm3 keep their own engine-reported geometry resize (their towers run in the engine and report exact patch/merge/min/max - REPORT open question 3, unchanged, and the plan's "first" wording covers the sequencing) |
| 2 | Planned loan = the stored peak at that maximum input from configs/vision-memory.json; expose as `--vision-loan-mib <n>` on the engine argv (both starts) | DONE - 72ba1d3ea3 (serve/server.py:3592-3618, argv at :12498 QFN and :13048 serve), with the raw-config bug M1 fixed at both sites (3c10aee84b, :13048, :13172) |
| 3 | Overrun: log + count `saguaro_vision_overrun_total`, send `VOVER <mib>`, raise the stored peak; above ~2x log `vision.suspect_bug{proc, loan, used, picture_wh}` and do NOT raise; never stop the encode | DONE - 72ba1d3ea3 (serve/server.py:3669-3717, :4948-4971, :7301-7308, :7014-7021), wiring 58ebacec63, picture_wh b5fc8aae76; nit fixes d63b635995/70b5678710/d33e129419/62d9917c96/d092eefd59d refine it without changing the decision |
| 4 | Tests (extend test_vision_elastic or a new one): scaling bound, peak raise, >2x flag without raise, VOVER sent, no stop mid-encode | DONE - new module serve/test_vision_scale_server.py (55b8ce5cd8), all five behaviours pinned plus the fix tests; 31 tests re-run OK by this review |
| 5 | Run ONLY the vision tests; do not change the web page | DONE - the coder ran only the two vision modules; this review re-ran the same two, one at a time, CPU-only; no web page in the diff |
| 6 | REPORT with "Rules checked" (MEM-12, MEM-13, D-026, D-031) | DONE - 1a30c84bd1, with the misidentified wiring claim corrected in 5675f56ebd (REPORT:25-34, :152-155); FIX-REPORT d6ad6e9cc8 maps every first-round finding to its fix commit |

No required item is open, so the verdict is a merge verdict. The two nits above are recorded for the manager;
neither needs a fix commit to merge, though nit 1 (two EOF newlines) is worth folding into the next touch of
those files.

## GPU tests left to the manager (none run here - no GPU, no engine, no nvidia-smi)

Carried from the first review and the FIX-REPORT (its list, unchanged):

1. `--vision-loan-mib` reaches a real engine and the planner counts it (needs p3-vision-loan-engine /
   p3-plan-at-load to accept the argument; an engine that stops at an unknown flag would refuse it - REPORT open
   question 1).
2. The overrun fires on a real encoder: counter rises, `VOVER` absorbed through the give-way table, peak raised in
   vision-memory.json.
3. The >2x suspect flag on a real runaway, with the picture's dimensions, peak not raised.
4. Scaling bounds a real picture's memory: a large picture scaled to the tower maximum, encoder peak stays at the
   planned loan.
5. The encode is never stopped mid-encode under an overrun.
6. The same 2-5 on the QFN elastic encoder (H1's path): an overrun on a real elastic encoder counts and absorbs,
   the >2x flag names the real picture dimensions, scaling bounds a real picture there, the encode is never stopped.
7. M1: a small-card on-demand config whose chosen cap is below 4096 - confirm `--vision-loan-mib` is exposed at
   load, the planner counts it, and the overrun check is active.
8. (New, from nit 2) An elastic config naming no `max_tokens` on a card that holds a cap-4096 peak: confirm the
   loan is the conservative over-plan the code implies (or add the config's `max_tokens` to the setup so the
   budget and the key agree).

Rules checked: MEM-12, MEM-13 (ref/SPEC-saguaro.md), D-026, D-031 (ref/DECISIONS.md); VER-6 plan conformance
carried out by the table above; tools/review_lint.py run on this file - OK.