# REPORT-card-runner-fixes.md - the card batch's three gaps, the defaults, the tests (code-only, no GPU)

Run of 2026-12-13 in the worktree `saguaro-q1-card-runner-fixes`.  The plan is `PLAN-card-runner-fixes.md`
(1.3.9 tooling, code-only); its base is `saguaro/q1-card-prep-138` (`bench/card-138/`), which the worktree
started BEHIND at `cde67168cb` - the branch was fast-forwarded (`git merge --ff-only`) to the base's tip
`ca09d4732e` before any edit, so `bench/card-138/` was present and the history below sits on it.  Coder
role: **no GPU of any kind** (no CUDA/HIP test binary, no engine, no server started, no `nvidia-smi` run -
the code calls it only in a real run on a card box, and the tests stub it), no sub-agents, no questions
asked, relative paths only, scratch under `scratch/`.

The 12-13 card runs found three gaps in `bench/card-138/run_batch.py`; all three are fixed here, with the
plan's two defaults, the unit tests and the dry-run's step-by-step protocol print.  Six commits, one per
step (plus one docstring follow-up), each naming its files (no `git add -A`), no attribution trailers.

## 1. What changed

| file | what it is |
| --- | --- |
| `bench/card-138/run_batch.py` | the protocol, RUN (gap 1); the FAIL-LOAD record and the loop that goes on (gap 2); the graded deltas in `port_figure` (gap 3); the `--python` / `--exe` defaults and the dry-run's step-by-step protocol print (the plan's "also") |
| `bench/card-138/table.py` | the grade reads ALL FOUR figures (gap 3): `metric_deltas`, `lost_metrics`, `READ_WIN_PCT`, the `KEEP-WIN` and the `FAIL-LOAD` words, the DROP-candidate line; `verdict`/`row`/`keep_drop_line`/`render` take the failure's words |
| `bench/card-138/test_card138.py` | NEW: the unit tests for the grading and the protocol decisions (36 checks, CPU only) |
| `bench/card-138/README.md` | the run protocol (step by step), the new keep/drop rule, the defaults, the tests |

Nothing else changed: no engine, no serve, no test, no doc outside `bench/card-138/`; `serve/qfn_engine.py`
untouched (the generated-file rule is moot); the CHANGELOG untouched (the base branch's own precedent: the
batch is tooling, recorded in reports).

Commits: `6c3fa65af7` (step 1, the protocol), `99f49c4a7a` (step 2, FAIL-LOAD), `e29005361e` (step 3, the
grade), `c29bcdcfc1` (step 4, the defaults + the dry-run's steps), `18cdc10719` (step 5, the tests + the
README), `b8742f9f59` (step 5b, two docstrings that still named an exclude token that is not one).

### Gap 1 - the protocol, printed AND run

The batch printed the box's protocol and never ran it (on mangonel production stayed loaded and the test
load failed for room).  A real run now takes it, step by step (`run_batch.py`, the
"production off the cards, RUN" section), and `--dry-run` prints the same steps (`protocol_steps`):

* **mangonel**: `touch /tmp/mangonel.hold` (the agents held) -> **POST
  `http://127.0.0.1:8080/api/models/unload/Qwen4-35B-A3B-UD-Q4_K_XL`** through llama-swap with the key from
  the new `--api-key-file` (read into a variable, sent as `Authorization: Bearer`, never printed - the plan's
  clause; llama-swap itself stays up) -> **wait until no `saguaro-qfn` compute app is on any card**
  (`nvidia-smi --query-compute-apps`, every 2 s, up to 120 s; a box whose `nvidia-smi` does not answer
  FAILS CLOSED - the wait's condition cannot be verified, and running beside production is the 12-13
  failure) -> **re-checked before EVERY load** (back on the cards: the unload runs again, then the wait;
  still there: the batch stops) -> **restored at the end and on ANY failure** (the `finally`: `rm
  /tmp/mangonel.hold` + ONE keyed request `GET /v1/models`, best effort, a failure a NOTE).
* **mortar**: `:8080`'s own `/v1/models` listing read (keyed) - **ONLY if a model is loaded** (the server's
  own `status` field), **POST `/models/unload`** with the production key; nothing loaded: nothing to do;
  re-checked before EVERY load (loaded again: the unload runs again; still loaded: the batch stops); nothing
  owed at the end (the service stays up and reloads on the next request).
* **p40**: **SIGTERM ONLY the `llm`-owned `serve/server.py`** production Qwen4 process - the choice is the
  production config's name in the command line AND the process's owner (`prod_server_pids` over `/proc`;
  the beta install, this batch's out folder and port excluded as defence in depth), **once its own log shows
  no request for 5 min** (`log_quiet_s` on the log's tail, release_gate's Paul fallback's own pattern; up to
  10 min, then the batch stops - an answer is never cut), SIGTERM -> 90 s -> SIGKILL (the gate's
  `p40_stop` shape); **llama-swap's unload API is NEVER used and GPU 0 is NEVER touched** (the choice is by
  name and owner, never by card, and the card guard keeps the batch on GPU 1); re-checked before EVERY load
  (llama-swap may reload for an in-flight request).

The hold is touched BEFORE the unload (the plan's sentence lists the POST first; the gate's `_prod_wrap`
holds then stops, and a hold after the unload leaves a window where an agent's request reloads production -
the safer order is the one run, disclosed below).  The owner check fails closed when the box has no `llm`
user.  A re-check that fails stops the batch rather than grading FAIL-LOAD: measuring beside production is
what the protocol exists to prevent, and the plan's FAIL-LOAD clause is about a load that fails, not about
the cards being unclean.

### Gap 2 - FAIL-LOAD, not a dead batch

One failed load (a switch that refuses to start) no longer aborts the batch: `run_load`'s exception (or
`SystemExit` - the context guard's) becomes a `failed_record` (the failure's words, the two logs' paths,
`failed: true`), its `record.json` is written like any load's, the ports it carried are graded **FAIL-LOAD**
in the row and the keep/drop line (`fail_by_port` maps them; the first failure in schedule order wins), and
the next load runs.  The baseline failing grades every port it carries FAIL-LOAD (their off arm never
existed).  This is the review's INFO-2 fixed.

### Gap 3 - the grade reads all four figures

`table.metric_deltas` folds the off/on arms into the four graded deltas - the decode, the 8K read, the 32K
read and the resumed TTFT - and `verdict` grades them (the plan's words):

* **KEEP-WIN**: exact, decode FLAT (inside the band), and the 8K or the 32K read wins by at least 3 % -
  the threshold is `max(3 %, band)` ("beyond the noise band": at the default band 2 a 3 % win is beyond it;
  at band 5 a 3 % win is noise).  The plan's case: **Dense F32 on the P40, +7 % reads with decode flat, read
  neutral under the decode-only rule** - it now reads KEEP-WIN (the demo shows it).
* **the DROP candidate**: a loss beyond the band on ANY graded figure - decode, a read, or the TTFT (a TTFT
  past the band is a loss; the sign is the server's) - is **KEEP-SLOWER**, the word the table already used
  for "the switch stays off"; the line now says "a DROP candidate" and names the lost figures.  A loss
  beats a win (a read win with a 32K loss past the band is the DROP candidate).
* unchanged: KEEP (exact + decode >= band faster, the house rule), DROP-DIFFERS, NEEDS-KL (the KL gate
  decides before any speed grade), NO-SWITCH, PLACEHOLDER, NOT-MEASURED.  A metric neither arm measured
  grades nothing (`None`): a reads-only `--arms` pass still grades its reads; only an all-`None` fig is
  NOT-MEASURED.

`port_figure` carries the deltas (`read8k_delta`, `read32k_delta`, `ttft_delta` beside `decode_delta`) so
the record says what the verdict graded.

### The plan's "also"

* `--python` defaults to **`<install>/.venv/bin/python`** (`pick_python`: the system python lacks jinja2
  and the server dies at start; a tree without the venv falls back to the running interpreter and prints a
  NOTE).  The header line now shows the python it picked.
* `--exe` is **no longer owed** and defaults to **the config's own exe** (`owed()` dropped its item;
  `cardrun.test_exe` keeps the config's exe when `SAGUARO_TEST_EXE` is unset; the header and the results
  say "(the config's own)").
* `--dry-run` shows **each protocol step** in order - claim, the host's production-off steps (the URLs, the
  hold file, the keyed unload, the waits, the re-check), the clock lock, the loads, the restore, the unclaim
  - and honours `--no-claim` / `--no-clocks` by dropping their steps only.

## 2. Tests run (off-card, CPU only, the plan's module one at a time)

| what | result |
| --- | --- |
| `bench/card-138/test_card138.py` - the plan's unit tests (the grading + the protocol decisions) | **36 checks, OK** (`scratch/final-tests.txt`); re-ran green from the repo root AND from `scratch/` (no cwd dependence).  Grading: the four deltas, the plan's KEEP-WIN case, the `max(3 %, band)` threshold, a loss on ANY figure (decode / 8K / 32K / TTFT) as the DROP candidate, a loss beating a win, reads-only passes, FAIL-LOAD over everything, the keep/drop lines, the row/render.  Protocol: the nvidia-smi parse, the quiet log's age, the llm-owned process choice (owner, the excludes, GPU 0 never by card), the keyed requests (the key read into a variable and never printed; a refusal says `--api-key-file`), the mangonel off-then-restore with its I/O stubbed, the mortar conditional, `read_key`/`pick_python`/`owed`, the FAIL-LOAD record and its port mapping, `port_figure`'s deltas, and the dry run's step-by-step print on all three hosts |
| `python -m py_compile` on all five `bench/card-138/*.py` | clean |
| `run_batch.py --dry-run` on mangonel / mortar / p40 | rc 0 each (`scratch/final-dry-*.txt`): the protocol step by step, the schedule, the estimate, the planned table; `--no-claim --no-clocks` drops only their steps (`scratch/step5-dry-noclaim.txt`) |
| `table.py --host p40 --demo` | rc 0; the `KEEP-WIN` row for `p40-dense-f32` (+7 % reads, decode flat) and its line (`scratch/final-table-p40.txt`) |

**Not run, and why:** no engine, no server, no card, no `nvidia-smi`/`rocm-smi`, no clock command, no
`/tmp` write, no `curl` to a production port - the protocol's real-run path is the manager's (section 3);
its decisions are unit-tested with the I/O stubbed.  The plan names this one test module; nothing else was
run.  `bench/` is on neither CI discovery path (`serve`, `tools`), as the whole folder was not - wiring it
in is the manager's call.

## 3. What is left to the manager (the GPU list)

1. **the three batches, one per host, with the protocol now RUNNING** - the first real run is the protocol's
   own verification: mangonel (the keyed unload, the hold, the wait, the re-checks, the restore), mortar
   (the conditional `:8080` unload), p40 (the quiet wait, the SIGTERM, the re-checks).  `--api-key-file`
   names the production key on mangonel and mortar (read into a variable, never printed);
2. the ports' ctest parity gates named per row (`sampler_parity`, `mmq_qwen4_parity`, `iq_parity`,
   `iq_multi_parity`, `prefill_fused_moe_test`, `mmvq_il_parity`, `gemm_f32_parity`, `native_multi_parity`,
   `q8_gemv_bench`);
3. `lane-mgpu-race`'s 2-GPU trigger regime (the recipe in its row);
4. `save-pingpong`'s on-card save smoke with `--session-dir`;
5. the KL gate for the non-exact ports (`--kl`, or the printed `tools/qfn/kl.py` lines);
6. the engine builds themselves (CUDA sm_75, CUDA 12.x sm_61, HIP gfx1201) - the batch assumes they build.

REPORT-card-prep-138.md section 7's per-host commands stand, with `--api-key-file` added on mangonel and
mortar.

## 4. Open questions and disclosed deviations

1. **A boundary slip, found and fixed before any commit.**  The test module's first run had a scratch-path
   bug (`HERE.parents[2]` is `/data/llm`, not the repo root), so its temp folders were created under
   `/data/llm/scratch/` - outside the worktree.  Each folder was removed by the test's own
   `addCleanup(shutil.rmtree)` when its test ended; the `/data/llm/scratch` directory itself (created by
   `mkdir(exist_ok=True)`, if it did not exist) was NOT touched again - the rule is no read, list or write
   outside the worktree, and an empty directory left there is the manager's to remove.  `_scratch_root` was
   fixed to `HERE.parents[1]` before the step-5 commit; every run after it stayed inside `scratch/` (the
   first run's output - which showed the stray path in the hold-file line - is the console history of this
   run; the saved `scratch/*.txt` files hold the fixed runs).
2. **The hold is touched before the unload** (the plan's sentence lists the POST first; the gate's
   `_prod_wrap` holds then stops).  A hold after the unload leaves a window where an agent's request makes
   llama-swap reload production mid-step; the run takes the safe order.
3. **KEEP-SLOWER is the DROP candidate's word.**  The plan says "a DROP candidate"; the table's established
   word for "the switch stays off, the figure is the reason" is KEEP-SLOWER, so the verdict keeps it and the
   row/keep-drop line say "a DROP candidate" and name the lost figures.  Renaming the word is the manager's
   call if the card reports should say DROP.
4. **The win threshold reads `max(3 %, band)`.**  "Wins reads by >= 3 % beyond the noise band": at the
   default band (2) a 3 % win is beyond it; at a wider band a 3 % win is inside the noise and grades
   neutral.  Both readings meet at the default.
5. **A TTFT win grades nothing by itself** (the plan's KEEP-WIN is the reads' clause); the TTFT is graded
   as a loss only.  A decode win stays KEEP (the house rule).
6. **`nvidia-smi` failing closed on mangonel**: a box whose `nvidia-smi` does not answer stops the batch
   (the wait's condition cannot be verified).  All three card boxes have it; a box without it cannot run
   the mangonel batch by this plan's own clause.
7. **The p40 quiet wait's ceiling is 10 min** (the plan names the 5-min quiet rule, not a ceiling; the
   gate's `INFLIGHT_MIN` is the house reading - then the batch stops, an answer is never cut).
8. **The re-check failure stops the batch** (section 1, gap 1) rather than grading that load FAIL-LOAD.
9. **The base branch's review findings are NOT in this plan's scope and stand open** (REVIEW-RESULT.md):
   MEDIUM-1 (the config load does not carry the baseline's explicit-off env - the p40 config port's arm is
   confounded by `SAGUARO_DENSE_F32`), MEDIUM-2 (chats2 swallows a failed request - with gap 2's fix a
   single-request arm's failure now FAIL-LOADs the load and the batch goes on, but the chats2 pair still
   reports the survivor's figures), MEDIUM-3 (`update_results` never replaces a section), MEDIUM-4 (the
   two-pass `--arms` workflow overwrites the first pass's records), LOW-1..3 and the nits.  Each is a
   one-line fix in `ports.py` / `arms.py` / `table.py` / `run_batch.py`; none was touched here.
10. **The mangonel unload's model id is the host's fact** (`Qwen4-35B-A3B-UD-Q4_K_XL`, the constant
    release_gate.py carries for the same box); a box whose llama-swap id differs needs the constant changed
    (one line, `MANGONEL_UNLOAD`).

## 5. Hygiene

- Six commits, each naming its files; no `git add -A`, no `git stash`, no `cd`, no sub-agents, no questions
  asked, no attribution trailers (`Co-Authored-By` / `Claude-Session` / `Assisted-by`).
- The worktree started at `cde67168cb`, an ancestor of the plan's base; `git merge --ff-only
  saguaro/q1-card-prep-138` brought it to the base's tip `ca09d4732e` (no new commit - a fast-forward), so
  `bench/card-138/` was present before the first edit.
- No GPU of any kind: no CUDA/HIP binary, no engine, no server started, no `nvidia-smi` / `rocm-smi` run
  (the code calls them only in a real run on a card box; the tests stub them), no clock command, no `/tmp`
  write.  The one boundary slip is disclosed at section 4.1 (found, fixed before any commit, the stray
  folders removed by the tests' own cleanup, the directory itself not touched again).
- `serve/qfn_engine.py` untouched; no engine, serve, test or doc source outside `bench/card-138/` changed.
- `scratch/` (gitignored) holds the run's artifacts: the dry runs (`final-dry-*.txt`,
  `step5-dry-noclaim.txt`), the demo table (`final-table-p40.txt`), the test runs (`final-tests.txt`) and
  the per-step intermediates (`step1-`..`step5-*.txt`).
- `REPORT-card-runner-fixes.md` is force-added past the shared `info/exclude` (which names `REPORT-*.md`),
  the house way; `PLAN-card-runner-fixes.md` stays untracked.