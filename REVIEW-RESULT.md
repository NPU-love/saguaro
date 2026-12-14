# REVIEW-RESULT.md - card-runner-fixes: MERGE-WITH-NITS

Reviewed `git diff cde67168cba1de508992100b75664a22f5af2f84..HEAD` in this worktree against
`PLAN-card-runner-fixes.md` and `REPORT-card-runner-fixes.md`. The range carries two bodies of work: the
base branch's `bench/card-138/` tooling (reviewed at `ca09d4732e`, whose REVIEW-RESULT is itself in the
range and whose open findings the report discloses as out of scope, REPORT section 4.9) and the six new
commits under review here (`6c3fa65af7` the protocol run, `99f49c4a7a` FAIL-LOAD, `e29005361e` the four-
figure grade, `c29bcdcfc1` the defaults + dry-run steps, `18cdc10719` the tests + README, `b8742f9f59` the
docstring fix, `8117bc9a8f` the report). The base findings were re-checked where the new code touches them
and are listed below as carried, not re-litigated.

**Verdict: MERGE-WITH-NITS.** No HIGH: nothing in the diff flips a keep/drop verdict on the normal path,
the batch is the manager's card-box tool whose first real run is already the manager's verification step
(REPORT section 3 item 1), and the plan's three gaps are each implemented as the plan names them. One
MEDIUM (the p40 in-flight check) should be resolved or consciously accepted BEFORE the real p40 batch
runs - it is the one finding with a path to cutting a production answer, the thing the protocol exists to
prevent. Then three LOWs and three NITs, each small.

## MEDIUM

**MEDIUM-1 - the p40 quiet rule is the check release_gate DEMOTED after it cut answers, and its regex
misses the box's own done-line format** (`bench/card-138/run_batch.py:131`, `:385-399`, `:413-426`,
`:544-558`, `:582-591`). Two parts:

* The repo's own fixture of the production log format (`tools/test_soak_report.py:27`:
  `2026-12-10 08:05:00.000 [req a conv b slot 0] [saguaro] done: ...`) shows the `[saguaro] done:` line
  carrying a `[req ...]` prefix between the timestamp and the marker. `REQUEST_LINE` (run_batch.py:131) is
  anchored - timestamp IMMEDIATELY followed by the marker - so on that format it never matches a done line.
  Only the engine's `saguaro serve: prompt` line matches (engines/qfn/src/program/generate.cpp:28625,
  emitted at the end of the read phase). The plan's "no request for 5 min" therefore reads, on the box, as
  "no prompt-READ line for 5 min": an answer still decoding more than 5 min after its read line looks quiet
  and gets SIGTERM'd (run_batch.py:556) - or re-checked-then-stopped before a later load
  (run_batch.py:589). The unit test (test_card138.py:190-197) pins a done-line WITHOUT the prefix, so it
  passes on a format the fixture says the box does not use. (The gate's fallback grep,
  tools/release_gate.py:317, carries the same anchor - fine there, because it is a fallback.)
* Deeper: even with the done line matching, the done line appears only at the ANSWER's end - the log is
  quiet while a long answer runs. That is exactly the 12-10 failure the gate records: "the log wait cut 4 +
  3 production answers under --batch - the engine writes no per-second progress, so the log is quiet while
  answers run" (tools/release_gate.py:330-333), which is why the gate moved to the server's own /metrics
  (live.active / live.queued == 0) as its PRIMARY in-flight check and left the log-quiet as the fallback
  only (tools/release_gate.py:47, :157-161, :288-290). The batch adopts the fallback's pattern as the ONLY
  in-flight rule - the plan names the log rule ("once its log shows no request for 5 min"), and the coder
  implemented the plan faithfully, but the plan's own stated goal ("an answer is never cut", REPORT
  sections 1 and 4.7) is not what the implemented rule guarantees for answers past 5 min. The 10-min cap
  (run_batch.py:422-424) guards "the log never goes quiet", not "the log goes quiet mid-answer".

The report calls this "release_gate's Paul fallback's own pattern" (REPORT section 1) without disclosing
that it is the gate's demoted fallback and that the gate's primary check is absent here. Fix before the
real p40 batch: either the gate's /metrics check as primary (the gate's own shape), or at minimum unanchor
REQUEST_LINE / allow the optional `[req ...]` prefix so done lines count, and say on the box which log
format the quiet rule actually sees. Until then the p40 run on the GPU list carries this risk.

## LOW

**LOW-1 - `pid_alive` reads PermissionError as dead, so `stop_pids` can report success for a live
process** (run_batch.py:429-434, :446-448). `os.kill(pid, 0)` raising PermissionError means the process
EXISTS but the caller cannot signal it; `pid_alive` returns False, the wait loop at :446-448 sees no alive
pids and returns `[]` - and the callers treat `[]` as the fail-closed proof that production is stopped
(run_batch.py:556-558, :589-591). The SIGTERM's own PermissionError is printed (:444) but the batch
proceeds beside production. Trigger is narrow - the batch run on p40 as a user that cannot signal the
llm-owned server (off-protocol: the box's tools run as llm) - but it breaks the function's own docstring
("Returns the pids still alive after it - the caller's fail-closed condition") in the one direction the
protocol cannot afford. One line: PermissionError -> alive.

**LOW-2 - when the baseline load fails, config-key ports grade NOT-MEASURED, not FAIL-LOAD**
(bench/card-138/ports.py:346-348, run_batch.py:1099-1107, table.py:99-100). The baseline load carries only
the switch and no-switch rows, so `fail_by_port` (run_batch.py:746-755) never maps `mtp-q4-minp`; its fig
is None (the off arm never existed) and the verdict says NOT-MEASURED ("the load did not produce figures;
re-run it", table.py:159-163) while every other port says FAIL-LOAD with the baseline's failure words. The
report's claim is accurate as written ("every port it carries", REPORT section 1 gap 2) but the two
treatments in the same scenario are inconsistent - the config port lost its off arm the same way.

**LOW-3 - `estimate()`'s OVER list compares against MAX_MIN_DEFAULT, not `--max-min`** (run_batch.py:886).
Carried from the base review (LOW-2 there), unchanged here; noted because the dry run the plan asks for
prints it (run_batch.py:995-999).

## NIT

**NIT-1 - `protocol_steps` prints a clock-unlock step on mangonel even under `--no-clocks`**
(run_batch.py:640-642): the lock step is gated on `not args.no_clocks and clocks`, the unlock post-step is
not - while the real run unlocks only if it locked (run_batch.py:1074-1076, :1091-1092). Visible in the
coder's own artifact: `scratch/step5-dry-noclaim.txt:94` shows "clock unlock" with no lock step. The
report's "--no-claim / --no-clocks drops only their steps" (REPORT section 1) overstates by this one line.

**NIT-2 - the KEEP-WIN line prints `+0.0%` for a read that was never measured** (table.py:178-182,
`d["read8k"] or 0.0`): a reads-only `--arms` pass - an anticipated workflow, pinned at the verdict level by
test_card138.py:119-121 - prints a false zero for the other read. Should print `-` (the row's own `_num`
convention).

**NIT-3 - `mortar_unload` always says "(keyed)" and its refusal names no key file** (run_batch.py:513-517),
where `mangonel_unload` handles both (run_batch.py:473-478, the `--api-key-file` hint on refusal). A
mortar unload refused for a missing key (or a 404 where the box's config has no `model_management`,
serve/server.py:12708) prints nothing pointing at `--api-key-file`; `mortar_has_model` covers the 401/403
case (:499-502) but not this one.

## Carried from the base review (disclosed out of scope, REPORT section 4.9 - re-checked, still present)

* MEDIUM-1 the config load carries only the host companions, not the baseline's explicit-off env
  (ports.py:371 `dict(comp)`; run_batch.py:678-682 merges the load env over the config's own) - on p40 the
  config/mtp-q4-minp arm runs with the config's `SAGUARO_DENSE_F32` against a baseline arm at `=0`.
* MEDIUM-2 chats2's worker threads swallow a failed request (arms.py:249-263) - with gap 2's fix a
  single-request arm's failure now FAIL-LOADs the load, but the chats2 pair still reports the survivor's
  figures.
* MEDIUM-3 `update_results` never replaces a section (table.py:209-216: the marker `"## <host>"` is derived
  from the title's last token but the inserted block starts with `"# card-138 on <host>"`, so `start` is
  always None and every `--results` re-run appends a duplicate).
* MEDIUM-4 the two-pass `--arms` workflow overwrites the first pass's records (same `record.json` /
  `results.json` paths).
* The base's LOWs (the dead `wall` fallback arms.py:229-230 vs :287; `arms.port_records` dead) and NITs
  (`context_check` guards resumed turn 1 only, run_batch.py:799-801; `gpu_guard` raw ValueError; `claim()`
  waits with no timeout) - unchanged here.

## Verified clean per the brief

* **The diff's file set**: `bench/card-138/{run_batch.py,table.py,test_card138.py,README.md}` plus the two
  REPORT/REVIEW docs - nothing under `serve/`, `engines/` or `tools/`. The feature-off clause holds
  trivially (byte-identical paths: the batch is a bench tool, no engine/serve behaviour changes); the
  generated-file rule is moot and met (`serve/qfn_engine.py` untouched, nothing regenerated).
* **The plan's three gaps, as implemented**: gap 1 - the protocol now RUNS (run_batch.py:1071-1093:
  `PROD_OFF[host]` before the first load, `PROD_RECHECK[host]` before EVERY load at :1079, `prod_restore`
  in the `finally` at :1093 so it runs on ANY failure; `prod` is created before `prod_off` so a half-way
  death still restores, :1065); the hold is touched before the unload and the deviation is disclosed
  (REPORT section 4.2, the safer order); mangonel's wait fails closed when nvidia-smi does not answer
  (:300-312); the re-check failure stops the batch rather than grading FAIL-LOAD (disclosed, REPORT
  section 4.8). Gap 2 - `except (Exception, SystemExit)` at :1082 -> `failed_record` (:732-743, its
  `config.json`/`serve.log`/`engine.log` paths match cardrun's actual locations,
  tools/card_tests/cardrun.py:449-450, :551) -> the loop goes on; `run_load`'s own `finally: srv.stop()`
  (run_batch.py:727-728) stops a half-started server, and `CardServer.stop` is safe before start
  (cardrun.py:497-502, `proc is None` -> return). Gap 3 - `metric_deltas`/`lost_metrics`/`verdict`
  (table.py:65-116) grade all four figures; the plan's KEEP-WIN case is pinned (test_card138.py:91-93) and
  shown by the demo (scratch/final-table-p40.txt:14,28 - re-read, the row and line say KEEP-WIN); the win
  threshold is `max(3 %, band)` (table.py:112); a loss beats a win (lost_metrics checked first, :108);
  `port_figure` carries the four deltas (run_batch.py:862-865). The plan's "also": `--python` defaults to
  `<install>/.venv/bin/python` with a NOTE fallback (run_batch.py:147-157), `--exe` no longer owed
  (:135-144; cardrun.test_exe keeps the config's exe when `SAGUARO_TEST_EXE` is unset, cardrun.py:96-106),
  `--dry-run` shows each protocol step (run_batch.py:1027-1042, `protocol_steps` :623-667).
* **Host facts cross-checked against the repo**: `MANGONEL_UNLOAD` and the hold match release_gate.py:173
  and :272; `P40_LOG`/`P40_CFG` match release_gate.py:155-156; the 10-min cap matches the gate's
  `INFLIGHT_MIN` (release_gate.py:168); Bearer-or-x-api-key matches serve/server.py:9921-9922; the
  `/v1/models` status shape (`{"value": "loaded"}`) matches serve/server.py:9879 and :10236; `/models/unload`
  exists (serve/server.py:9435, :10315); the batch's own server starts as `-m serve.server`
  (cardrun.py:467-469), so `prod_server_pids`' `serve/server.py` name filter cannot match it (the step 5b
  docstring fix is correct); the REQUEST_LINE alternatives match the gate's fallback pattern
  (release_gate.py:317) - see MEDIUM-1 for what that pattern does and does not see.
* **Locks, threads, stdout**: the only lock in the diff is `claim()`'s single-level `flock`
  (run_batch.py:217-219, unchanged from the base) - no nested acquire of a non-reentrant lock anywhere; no
  new threads (grep clean); every new `print`/`say` is on the main thread (the protocol functions run
  synchronously in `main`; chats2's threads print nothing - base-verified, arms.py untouched).
* **Secrets**: the key is read into a variable (run_batch.py:253-262), sent only as the `Authorization:
  Bearer` header (:270-272), never printed, never in a URL, never in an exception's words (the refusal
  words at :477-478 and :501-502 name the flag, not the key); the test pins the never-printed property
  (test_card138.py:279-288); the diff's secret scan is clean; the README names only a key-file PATH.
* **Tests that really exercise the change**: I ran the plan's test module myself, one module, CPU-only:
  `/opt/llm/saguaro/.venv/bin/python bench/card-138/test_card138.py -v` -> **36 tests, OK** (rc 0, 0.04 s;
  output `scratch/review-test-card138.txt`). The module imports the changed `run_batch`/`table` and pins
  the new rules end to end: the four deltas, the plan's KEEP-WIN case, `max(3 %, band)`, a loss on any
  figure, loss-beats-win, reads-only passes, FAIL-LOAD over everything, the keep/drop lines, the row/
  render, the nvidia-smi parse, the quiet log's age, the llm-owned process choice (owner, excludes, GPU 0
  never by card), the keyed requests, the mangonel off-then-restore with I/O stubbed, `read_key`/
  `pick_python`/`owed`, the FAIL-LOAD record and its port mapping, `port_figure`'s deltas, and the dry
  run's step-by-step print on all three hosts (`rb.main --dry-run`, rc 0 each). Temp folders stay under
  the worktree's `scratch/` (the disclosed `_scratch_root` fix, test_card138.py:45-50) and are cleaned up
  (no `card138-test-*` leftovers after my run). What the module does NOT exercise: the `wait_cards_clear` /
  `wait_log_quiet` / `stop_pids` loops themselves (thin I/O wrappers over the tested conditions) - their
  decisions are pinned, their timing is the manager's first real run.
* **Hygiene**: `cde67168cb` is an ancestor of the base tip `ca09d4732e` (the fast-forward the report
  describes); the six step commits each name their files (`git show --stat`), no `git add -A`, no
  attribution trailers (`Co-Authored-By` / `Claude-Session` / `Assisted-by` all empty), the tree was clean
  before this review. The report's boundary slip (section 4.1) is disclosed, and my test run confirms the
  fix: every temp path in the output is under the worktree's `scratch/`.
* **My run stayed inside the worktree**: no path outside it read, listed or written (no `/tmp`, no
  `/opt/llm` except the named venv python, no other `/data/llm` folder); the only file written is
  `REVIEW-RESULT.md` plus `scratch/review-test-card138.txt`; no GPU of any kind - no CUDA/HIP binary, no
  engine, no server, no `nvidia-smi`, no clock command (the test module stubs every card I/O; the dry runs
  it drives touch nothing).

## The manager's GPU list (REPORT section 3 stands; this review adds one item)

1. the three batches, one per host, with the protocol now RUNNING - mangonel (keyed unload, hold, wait,
   re-checks, restore), mortar (conditional `:8080` unload), p40 (quiet wait, SIGTERM, re-checks);
2. the ports' ctest parity gates named per row (`sampler_parity`, `mmq_qwen4_parity`, `iq_parity`,
   `iq_multi_parity`, `prefill_fused_moe_test`, `mmvq_il_parity`, `gemm_f32_parity`, `native_multi_parity`,
   `q8_gemv_bench`);
3. `lane-mgpu-race`'s 2-GPU trigger regime;
4. `save-pingpong`'s on-card save smoke with `--session-dir`;
5. the KL gate for the non-exact ports;
6. the engine builds (CUDA sm_75, HIP gfx1201, CUDA 12.x sm_61);
7. **NEW - before the p40 batch: settle MEDIUM-1 on the box** - check the production log's real line
   format against `REQUEST_LINE` (does the `[saguaro] done:` line carry the `[req ...]` prefix the repo's
   fixture shows?), and decide between the gate's /metrics primary check and the one-line regex fix; the
   plan's "an answer is never cut" is not guaranteed by the log-quiet rule alone for answers past 5 min.

Hygiene of this review: REVIEW-RESULT.md is the only file written and committed (nothing else edited, no
`git add -A`, no `git stash`, no `cd`, relative paths only); the plan's test module ran once, CPU-only,
output under `scratch/`; no sub-agents; no questions asked; no GPU touched.