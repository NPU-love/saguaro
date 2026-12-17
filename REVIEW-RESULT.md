VERDICT: FIX-FIRST

Review of `git diff ec13d46d15155dadac13b73e718f3690a7d214e3..HEAD` (5 commits: 72ba1d3ea3, 55b8ce5cd8, 58ebacec63,
b5fc8aae76, 1a30c84bd1) against PLAN-p3-vision-scale-server.md and REPORT-p3-vision-scale-server.md. Read-only: no
code edited, nothing committed but this file. CPU-only: both plan-named test modules re-run one at a time with
TMPDIR=scratch (test_vision_scale_server 23 OK / 2.6 s, test_vision_elastic 25 OK / 5.2 s - both match the report);
no GPU, no engine, no nvidia-smi, no sub-agents.

The fix-first trigger is the plan-conformance clause, not a crash: plan goal 1 ("the server scales every picture to
the tower's maximum input - Qwen4/QFN tower first") is not met on the QFN elastic encoder, which is the very path
the plan's named lines (the lend flow, `vision_lend`) and P3-BREAKDOWN Q12 target, and the report describes the
wiring inaccurately (HIGH 1). MEDIUM 2 is a real correctness bug in the loan lookup that would also need a fix
commit.

## Findings

### HIGH

**H1. The QFN elastic encoder - the production Qwen4/QFN tower path this item targets - does not scale pictures
(plan goal 1, MEM-13, missing).**
`start_qfn` builds the elastic encoder with `QE.Vision` when the config says `"elastic": true`
(serve/server.py:12439-12441), and that class (serve/qfn_engine.py:3529) has its own `encode`
(serve/qfn_engine.py:3847-3882) with no `scale_to_tower` call and no `last_picture_wh`. The scaling was wired only
into serve/server.py's `Vision` (serve/server.py:3151, scaling at serve/server.py:3338-3341), which is NOT the
elastic VLEND encoder: it carries no `elastic` attribute (the lend gate `Service._vision_lends` reads it at
serve/server.py:4748), and the on-demand serve path attaches `lend`/`reclaim` lambdas to it separately
(serve/server.py:13060-13063). So on the QFN elastic path:
  - pictures reach the encoder unbounded - the loan is not the worst case at the stored peak's input, and the
    report's central claim ("the encoder never runs above the input its stored peak was measured at",
    REPORT-p3-vision-scale-server.md:26-29) does not hold there;
  - `picture_wh` in the overrun/suspect logs is always `(0, 0)` (`getattr(self.vision, "last_picture_wh", None)`,
    serve/server.py:7266, on an object that has no such attribute).
The Qwen4-serve path (serve/server.py:13016, :13060) and the QFN non-elastic path (serve/server.py:12446) are
scaled, so "Qwen4/QFN tower first" is half-done. REPORT-p3-vision-scale-server.md:25-26 calls serve/server.py's
`Vision` "the elastic VLEND encoder" - factually wrong about the class, and open question 3 (REPORT:134-138)
lists only ds4/hy4/mm3 as unwired, not the QFN elastic reader. Per the brief's binding clause a required item
missing makes this FIX-FIRST whatever the reason. (No elastic vision config ships in this worktree's configs/ -
the production QFN configs live on the machines - but the elastic path is real and is what Q12/ARCH 5.8 describe.)
Fix direction: scale in the QFN elastic reader's preprocessing (the manager decides where, given serve/qfn_engine.py's
header states it is the source and the generator tools/saguaro/extract_qfn_engine.py was deleted in e2586f74aa),
or scale in `Service.prepare` before `self.vision.encode` so every family's encoder is covered by the one helper;
either way a test that the elastic encoder's `encode` receives a bounded picture belongs with it.

### MEDIUM

**M1. The planned loan is read from the RAW vision config, so it is silently missed exactly when the on-demand
measurement picks a cap below 4096.**
The loan is looked up from `vcfg_in` / `cfg.get("vision")` (serve/server.py:13000 and serve/server.py:13119-13126),
i.e. without the normalization `vision_plan` does: on the on-demand path the measurement is stored under the CHOSEN
cap (`vision_footprint`, serve/server.py:3544-3572, key at :3546) and the returned `vcfg` is re-stamped
`max_tokens=fp[0]` (serve/server.py:3520). `vision_max_cap` on the raw config returns 4096 when the config names no
`max_tokens` (serve/server.py:3586-3588), so on a small card whose chosen cap is 2048/1024 the loan reader asks for
a key that was never written: `vision_loan_mib` returns None, `--vision-loan-mib` is not passed to the engine, and
the whole overrun check is gated off (serve/server.py:7264 tests `vision_loan_mib is not None`). Meanwhile the
scaling budget DOES use the normalized `vcfg` (passed to `Vision` at serve/server.py:13016/:13060), so pictures are
bounded at cap X while the loan looks for cap 4096. Read the loan from the normalized `vcfg` (or from `fp`
directly), both at the argv site and at the `svc.vision_*` setup.

### NITS (recorded, no action required to merge once H1/M1 are fixed)

- N1. `vision_raise_peak` creates a missing entry as `{"bytes": 0, "total": 0}` then sets `bytes`
  (serve/server.py:3642-3645): an entry with `total: 0` fails `vision_footprint`'s validity check
  (serve/server.py:3548 requires bytes>0 AND total>0), so the next on-demand load re-measures and overwrites the
  raised peak instead of planning it (MEM-13 "the next load plans it"). Unreachable through the Service (an overrun
  needs a loan, a loan needs a stored entry, and the raise then keeps the existing dict), but the test exercises
  the create path (serve/test_vision_scale_server.py:157-159) - worth a `total` guess or a comment.
- N2. `Service._vision_overrun` sets `self.vision_peak_mib = used_mib` even when `vision_raise_peak` returned True
  because the file was already at or above (serve/server.py:3639-3640 vs serve/server.py:4933-4935) - the in-memory
  peak can drift below the stored one.
- N3. `vision_overrun_counts` is incremented without a lock (serve/server.py:4930-4932) while `prometheus()` copies
  it under `status_lock` (serve/server.py:6979-6981) - benign counter race between concurrent turns.
- N4. `last_picture_wh` is only updated by image encodes (serve/server.py:3341); a video-only turn logs the
  previous turn's picture size in the overrun line.
- N5. `scaled_size`'s grid-snap walk can exit with `w*h > max_pixels` when `grid*grid > max_pixels`
  (serve/vision_scale.py:55-59) - only for absurdly small budgets.
- N6. serve/vision_scale.py lacks a trailing newline (EOF, line 90).
- N7. Test gap (plan coverage still met): `ServiceOverrun` drives `_vision_overrun` directly with a `used_mib`;
  the in-prepare trigger (serve/server.py:7264-7268) is only exercised in its no-op direction because the fake
  `Reader` has no `proc` (serve/test_vision_scale_server.py:234-261).

## Verified clean (the brief's checklist)

- **Correctness of what is there:** `vision_cache_key` is byte-identical to the old inline key in `vision_footprint`
  (compared string-for-string; serve/server.py:3576-3583 vs the removed f-string in the diff). The overrun decision
  (`vision_overrun`, serve/server.py:3652-3694) matches D-026/MEM-13: log + count + VOVER excess + raise-only-up,
  `> 2x` (exactly 2x is not flagged - test at serve/test_vision_scale_server.py:217-220) flagged without a raise,
  VOVER failure swallowed (serve/server.py:3687-3690). `_vision_used_mib` reads the encoder pid's device bytes from
  the Monitor snapshot's `now.vram[].procs` (serve/server.py:4895-4913) - that shape matches
  serve/telemetry.py:1166-1168 (`{int(pid): bytes}`), and `>> 20` matches the loan's bytes-unit.
- **Feature OFF byte-identical:** no vision config -> `vision_loan_args` returns `[]` (serve/server.py:3613-3618),
  engine argv unchanged on both starts (serve/server.py:12456, :13020), the prepare trigger gated off
  (serve/server.py:7264). A vision config with no stored peak -> argv unchanged. `Vision.encode` with
  `max_pixels=None` passes the bytes through untouched so the cache key is exactly what it was
  (serve/vision_scale.py:69-70, serve/server.py:3340-3342). `start_qfn`'s new parameter defaults to None
  (serve/server.py:12421); its only caller is updated (serve/server.py:13080). The two Prometheus rows are
  additive. (Scaling itself is unconditional for configs that name a budget - that is goal 1, not a regression.)
- **Locks / threads / stdout:** the new check runs inside the existing `enc_lock` + `_vision_active()` region
  without acquiring any new lock (serve/server.py:7236-7268); no nested acquire of a non-reentrant lock is
  introduced; `_vision_vover` is fire-and-forget and never waits (serve/server.py:4884-4892); log lines are single
  `print(..., flush=True)` lines in the house `[saguaro]` style (serve/server.py:3679-3686) - no interleaving risk
  beyond what the codebase already has.
- **Generated file:** serve/qfn_engine.py is untouched in the diff (4 files changed: serve/server.py,
  serve/vision_scale.py, serve/test_vision_scale_server.py, the REPORT). The VOVER sender lives in server.py's own
  QFN adapter (serve/server.py:12614-12621). Context for the manager: qfn_engine.py's header (line 3) says it is
  the source and the generator was deleted in e2586f74aa, so the extract-tool rule had nothing to bite here.
- **Tests really exercise the change:** the new module's `VisionScalesToTower` captures the bytes the fake encoder
  process is handed and asserts they are inside the budget (serve/test_vision_scale_server.py:89-118); the loan and
  raise tests run against real temp files; the Service tests assert VOVER lines, counters, the raised peak and that
  nothing is unloaded/reclaimed. No test was changed from answered to refused; no assertion weakened (the diff
  touches no existing test file; test_vision_elastic re-ran 25 OK).
- **No web page change** (the plan's "Don't") - no html/js in the diff. **No paths outside the repo, no secrets** in
  the added code (vision-memory.json sits beside the run config; tests use `tempfile`).
- **Commits:** each step is its own commit as the brief's rules require (72ba1d3ea3 steps 1-3, 55b8ce5cd8 tests,
  58ebacec63 wiring, b5fc8aae76 picture_wh, 1a30c84bd1 REPORT); no attribution lines in any of them.

## Plan conformance

The plan names no PLAN-UPDATE or RCA as binding. Its references live under ref/ in this worktree
(ref/P3-BREAKDOWN.md Q12, ref/DECISIONS.md D-026/D-031, ref/SPEC-saguaro.md MEM-12/MEM-13; the plan's
"arch-next/" paths are those files).

| # | Required item (plan) | Status |
|---|---|---|
| 1 | Before an encode, scale every picture to the tower's maximum input; one helper used by every family's preprocessor; Qwen4/QFN tower first | DONE for serve/server.py's `Vision` (72ba1d3ea3, b5fc8aae76; serve/vision_scale.py is the one helper) - but MISSING for the QFN elastic encoder (`QE.Vision`, the elastic VLEND path the plan's lend-flow lines target): see HIGH H1 |
| 2 | Planned loan = the stored peak at that maximum input from configs/vision-memory.json; expose as `--vision-loan-mib <n>` on the engine argv (both starts) | DONE (72ba1d3ea3; serve/server.py:12454-12456 QFN, :13000/:13020 serve, :3592-3618 readers) - with correctness bug M1 (loan read from the raw config) |
| 3 | Overrun: log + count `saguaro_vision_overrun_total`, send `VOVER <mib>`, raise the stored peak; above ~2x log `vision.suspect_bug{proc, loan, used, picture_wh}` and do NOT raise; never stop the encode | DONE (72ba1d3ea3, 58ebacec63, b5fc8aae76; serve/server.py:3652-3694, :4914-4937, :7260-7268, :6981-6987) |
| 4 | Tests (extend test_vision_elastic or a new one): scaling bound, peak raise, >2x flag without raise, VOVER sent, no stop mid-encode | DONE (55b8ce5cd8; all five behaviours pinned, 23 tests re-run OK by this review) |
| 5 | Run ONLY the vision tests; do not change the web page | DONE (only serve.test_vision_scale_server + serve.test_vision_elastic run, by the coder and re-run here; no web page in the diff) |
| 6 | REPORT with "Rules checked" (MEM-12, MEM-13, D-026, D-031) | DONE (1a30c84bd1) - but its scaling-wiring claim is inaccurate (H1) and it does not disclose the QFN elastic gap |

Row 1's gap is a required item missing, so per the brief's binding clause the verdict is FIX-FIRST regardless of the
reason. MERGE path: wire the scaling into the QFN elastic reader's preprocessing (manager decides the file, given
H1's note on qfn_engine.py's status) or lift the scale into `Service.prepare`, add the elastic-encoder bound test,
fix M1 (read the loan from the normalized vcfg / `fp`), and re-run the two vision modules.

## GPU tests left to the manager (carried from the coder's REPORT, none run here)

1. `--vision-loan-mib` reaches a real engine and the planner counts it (needs p3-vision-loan-engine /
   p3-plan-at-load to accept the argument; an engine that stops at an unknown flag would refuse it - REPORT open
   question 1).
2. The overrun fires on a real encoder: counter rises, `VOVER` absorbed through the give-way table, peak raised in
   vision-memory.json.
3. The >2x suspect flag on a real runaway, with the picture's dimensions, peak not raised.
4. Scaling bounds a real picture's memory: a large picture scaled to the tower maximum, encoder peak stays at the
   planned loan.
5. The encode is never stopped mid-encode under an overrun.
(Add for the fix commit: the same 2-5 on the QFN elastic encoder once H1 is fixed, plus a small-card on-demand
config for M1 - chosen cap below 4096 - confirming the loan is exposed and counted.)

Rules checked: MEM-12, MEM-13, D-026, D-031 (ref/SPEC-saguaro.md, ref/DECISIONS.md); VER-6 plan conformance carried
out by this file; tools/review_lint.py run on this file - OK.