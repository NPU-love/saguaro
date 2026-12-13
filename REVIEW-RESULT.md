# REVIEW-RESULT.md - card-prep-138, reviewed against PLAN-card-prep-138.md and REPORT-card-prep-138.md

**Verdict: MERGE-WITH-NITS.** The range `cde67168..HEAD` is ten commits adding one new operator tool
(`bench/card-138/`: ports.py, arms.py, table.py, run_batch.py, README.md) and the run's report. Nothing
existing changed, so the feature-OFF clause is trivially satisfied (byte-identical paths: there are none to
change), and the generated-file rule is moot (`serve/qfn_engine.py` untouched; no engine/serve/test/doc source
outside `bench/card-138/` - the diff's full file set is those six files). The batch runs end to end off-card as
the dry runs show, and **no finding below produces a wrong keep/drop verdict** - but four MEDIUM correctness
bugs sit in paths the manager's own workflow touches (the p40 config port, a chats2 request failure, `--results`
re-runs, the report's two-pass `--arms` scoping). All four are one-line fixes; they should land (or be
disclosed to the manager) before the card boxes run. No HIGH: nothing breaks the run, corrupts the product
path, or flips a keep/drop line.

## Findings, by severity

### MEDIUM-1 - the config load does not carry the baseline's explicit-off env: the p40 config port's arm is confounded

`bench/card-138/ports.py:371` builds the config load with `dict(comp)` - the host's companions only - while the
baseline (ports.py:343-345) writes **every** in-scope switch's off value explicitly. `run_batch.load_config`
(run_batch.py:197-200) merges `load.env` over the test config's own env block, so the config load's env is the
config's own SAGUARO_* values plus companions: every other switch falls back to the config's env or the
engine's defaults. This contradicts the tool's own contract in three places: the planner docstring
(ports.py:333 "config/<key>  the baseline with the port's run-config keys / engine flags"), run_batch.py:30
("config/<p>   the baseline with the port's run-config keys / engine flags"), and the dry run's own warning
that the config's env may set switches the baseline must override (run_batch.py:451).

On p40 this is **live, not latent**: `SAGUARO_DENSE_F32` defaults ON on sm_61 through the engine's
`nv_default_env` table, which skips only variables already set (`engines/qfn/src/core/nv_defaults.cpp:87`,
`setenv(..., 0)`; int-138c's docs/SETTINGS.md row "on on sm_61"). The baseline arm runs with `SAGUARO_DENSE_F32=0`
written explicitly (verified in the schedule: `scratch/review/schedule-p40.txt`), the `config/mtp-q4-minp` arm
runs with it unset - the engine's table turns it on - and `port_figure` (run_batch.py:562-568) compares those
two. The config port's decode/read figures are therefore confounded by exactly the switch the P40 box exists
to grade, and the dry run prints the gap without flagging it (`config/mtp-q4-minp   (nothing set)`,
dry-mangonel.txt:36). On mangonel it is latent unless the beta config's env block sets one of the four
switches - which is the very reason the baseline's explicit off values exist. The verdict is unaffected
(`mtp-q4-minp` is `exact: False` -> NEEDS-KL regardless of speed, table.py:61-62), so this misinforms the
reported figures, not a keep/drop line - but the figures are the arm's whole point (its gate row: "the engine's
own figures ... the decode tok/s"). Same gap would strip the mortar companion (`SAGUARO_FUSE_WAIT=0`, which
ports.py:39-41 promises "on BOTH arms") from any future config port on that host. Fix: `dict(base_env)` at
ports.py:371 (`base_env` is in scope there), and add the config port's name to the baseline's `ports` list
(ports.py:347) so the off arm is carried, not implicit.

### MEDIUM-2 - chats2 swallows a failed request: partial figures presented as a measurement, the load does not stop

`arms.run_arm`'s docstring promises "Raises on an HTTP error - a failed arm stops the load, its logs stay"
(arms.py:241-243). In the `chats2` branch the two `_post` calls run in worker threads (arms.py:249-260); an
`AnswerError` raised inside a thread does not propagate through `th.join()` (arms.py:261-262) - the thread
dies with a traceback on stderr and the main thread carries on. The arm then returns a record built from the
survivor: `total` sums one request, `total_tps` divides it by the pair's wall time (arms.py:263-268), and the
load continues with wrong numbers where the contract says a stop. `port_figure`'s exactness also degrades
silently: the missing chat's key drops out of the arm intersection (arms.py:322), so a port can read
`identical: True` over fewer arms than the row implies. (The single-request arms do raise as documented -
only chats2 is affected.) Fix: capture the exception in the thread (e.g. an errors list) and re-raise after
the joins.

### MEDIUM-3 - `table.update_results` never replaces a section: every `--results` re-run appends a duplicate

`table.update_results` (table.py:145-162) derives the section marker from the block's first line -
`"## %s" % text.splitlines()[0].split()[-1]` (table.py:152) - which for `render`'s default title
`"# card-138 on <host>"` yields `"## <host>"`. The block it inserts starts with the title line itself
(`"# card-138 on <host>"`, single `#`), so no line in the file ever equals the marker: `start` is always
`None` (table.py:153-156) and every update appends. Verified empirically (two updates over one file -> two
`# card-138 on mangonel` tables, zero `## mangonel` lines; script output under `scratch/review/`). The call
site is run_batch.py:577-578 (`--results`): the manager's "one results table per host" file accumulates
duplicates and a corrected table can never replace a stale one - the plan's named output is the thing broken.
Fix: match the block's actual first line (the title), or render the stored section with a `## <host>` heading.

### MEDIUM-4 - the report's documented two-pass `--arms` scoping silently destroys the first pass's records

Report section 7 ("Scoping a load") and section 9.7 tell the manager to split a host's arms across runs
(`--arms read8k,read32k` / `--arms decode512,chats2,resumed`) when the real model load runs past the ~3 min
assumption. Both passes write the same paths: every load's `record.json` (`out/loads/<load>/record.json`,
run_batch.py:552) and the combined `out/results.json` (run_batch.py:572) are overwritten by the second run,
whose schedule carries only its own scoped loads. The first pass's figures then exist only in that run's
stdout - silent data loss in the documented workflow, on the boxes the report itself anticipates needing it.
Fix: refuse (or warn) when `--out` already holds records, or fold the arm scope into the record paths.

### LOW-1 - the "wall" figure source is dead code; the report claims it exists

`figures()`'s last-resort decode fallback tests `rec.get("wall_s")` (arms.py:229-230), but `wall_s` is set by
`run_arm` only **after** `figures()` returns (arms.py:287) - the fallback can never fire, so when both
`timings` and the turn record are missing, `decode_tps` is silently absent rather than wall-derived. Report
section 4 ("wall time last - and every figure's `src` says which source gave it") describes a source that is
unreachable. Fix: pass the request's start time into `figures()`, or drop the claim.

### LOW-2 - `estimate()` checks the OVER list against the constant, not `--max-min`

`run_batch.estimate` (run_batch.py:373) compares `per_load` against `MAX_MIN_DEFAULT * 60`, ignoring
`args.max_min`: with `--max-min 10` a 6-minute load still prints "OVER the plan's 5 min per run". The
per-load budget check in `run_load` (run_batch.py:243) uses the argument correctly; only the dry-run's OVER
listing is wrong. Fix: pass `args.max_min` into `estimate`.

### LOW-3 - `arms.port_records` is dead code with a dead parameter, and the report's "AST scan clean" claim is off

`arms.port_records` (arms.py:329-345) is never called anywhere in the tree (the only match is its own
definition; `run_batch` carries its own near-duplicate, `load_figures`, run_batch.py:315-330) and its `arm_of`
parameter is unused. `ports.by_name` (ports.py:278) is likewise read only by the scratch guard check, not by
any shipped code. Report section 6's row "an AST scan for module-level names that are never read | clean"
therefore overstates: the scan evidently covered assigned names but not functions. Harmless, but the
duplicate `port_records`/`load_figures` pair can drift; delete it or gate one on the other.

### NIT-1 - report section 3's p40 enumeration is internally inconsistent

"p40 6 loads (baseline, three on-loads, config/mtp-q4-minp)" (REPORT lines 79-80) lists five items for a six
load schedule: p40 has **four** on-loads (`schema-refs` is in p40's scope, ports.py:196). The count "6" and
the schedules are right; the parenthetical is not.

### NIT-2 - "which the row says" about packing is not true of the results table

Report section 3 (line 74): packed ports' confounding "the row says". The results table's note column is the
static per-port note (table.py:95-100); only the pre-run schedule text carries the chunk's confounding note
(ports.py:361-362). After a packed run, the row itself says nothing about its chunk-mates - the load name in
`results.json` is the only trace.

### NIT-3 - stale evidence: the saved guard-check output predates HEAD's estimate constants

`scratch/card138/guard-check.txt` line 14 reads `estimate: (450.0, 450.0)`; re-run at HEAD it gives
`(300.0, 300.0)` (180 + 120, the constants commit 4b7ceba039 landed after the file was saved). Every other
line reproduces byte-identically (my re-run: `scratch/review/guard-check-rerun.txt`, rc 0, guards all still
refuse as claimed). The report cites the file as section 6's evidence; one line of it is history, not HEAD.

### NIT-4 - cosmetic: the config port's switch cell renders `"- "` (trailing space)

`table.row` line 77: `port.get("switch") or ("- " if port.get("read_at") == "config" else "-")` - the config
branch's `"- "` shows up as `-  ` in the dry table (dry-mangonel.txt:57). Use `"-"` and name the config keys
in the note (which already does).

### NIT-5 - `context_check` guards the resumed arm's turn 1 only

run_batch.py:292-294 counts `resumed1` for the context guard; turn 2's conversation (turn 1 + the answer +
`RESUMED_TURN2`) is never counted. Both prompts are small and the answer is capped at `max_new` (64), so the
gap is latent - but a near-limit context would truncate turn 2, the exact thing the guard exists to prevent.

### NIT-6 - `gpu_guard` raises a raw `ValueError` on a non-numeric config gpu

run_batch.py:118-120: `int(str(x).strip())` on e.g. `"cuda:0"` dies with a traceback instead of the guard's
clean `SystemExit` guidance. Parse defensively or catch and re-raise.

### NIT-7 - `claim()` waits on other hosts' claims with no timeout

run_batch.py:162-168: `while True` with a 4 s sleep, no ceiling - a stale `BUSY`/`CLAIM` line in
`/tmp/gpu-status` blocks the batch forever with only "waiting for:" on stdout. (The lock is a single-level
`fcntl.flock` on `/tmp/card-138.lock`, held for the run and closed in the finally - no nesting, fine.)

### INFO-1 - chats2 turn records can cross-attribute `ttft_ms`/`reused_tokens` (latent, unused in output)

Each chats2 thread calls `_turns_after(None, port, s)` with its own start (arms.py:255); the query returns
every turn since `s`, oldest first (serve/turn_record.py:101-108), so a thread whose request finishes second
can pick up the sibling chat's record - `figures()` takes the first record with `first_token_ms`
(arms.py:215-220). The chats2 row reports `total_tps` and per-chat decode from `timings`, not these fields,
so nothing printed is wrong today; the resumed arm is unaffected (`s2` is taken after turn 1 completes). If
the per-chat TTFT is ever surfaced, match records by time window or slot.

### INFO-2 - a failed single-request arm aborts the batch and loses that load's partial record

`run_load` raises through the main loop (run_batch.py:546-552), so loads after the failure do not run and the
failed load's `record.json` is never written (the write follows a clean return); the serve/engine logs under
`out/loads/<name>/` survive. Fail-fast is defensible (the docstring says a failed arm stops the load) and the
clock unlock / unclaim still run (run_batch.py:553-559) - noted so the manager knows a mid-batch failure costs
the remaining loads, not just the failed one.

### INFO-3 - verification re-run here (CPU only, one at a time, nothing GPU)

The plan names no test module; its verification clause is "dry-run every script (--dry-run) off-card", and
that is what I re-ran at HEAD (outputs under `scratch/review/`, all rc 0): `py_compile` on all four modules;
`ports.py --list` (18 rows: 4 int-138a + 11 int-138b + 2 int-138c + 1 placeholder, each row's source and
switch spot-checked); `ports.py --host {mangonel,mortar,p40} --schedule` (6 / 4 / 6 loads at pack 1, matching
the report; mortar's `SAGUARO_FUSE_WAIT=0` present in all four loads; p40's baseline writes
`SAGUARO_DENSE_F32=0 SAGUARO_SCHEMA_REFS= SAGUARO_SM61_Q8IL=0 SAGUARO_ZERO_COPY_COMBINE=0`);
`run_batch.py --dry-run` on all three hosts against the fixture config (`scratch/card138/fake-config.json`);
`--dry-run --pack 3 --arms read8k,decode512` (5 loads - packing and scoping both take); `table.py --host
{h} --demo` on all three (the `DROP-DIFFERS` and `NEEDS-KL` rows present); the guard check re-run (see NIT-3).
No dry run wrote anything (`scratch/card-138-<host>` is never created off-card) and none touched `/tmp`, a
clock command, a server or the engine. The 6b scheduler fix (9c268c3604) is what its message says: at pack 1
the chunk list now walks `switch_rows`, not `solo`.

### INFO-4 - the report's source claims verify against the git history inside the worktree

int-138a's `SWITCH-TABLE.md` (four rows, read at `saguaro/q1-int-138a`), int-138b's `REPORT-int-138b.md`
section 3 (eleven rows; all eleven names and the zerocopy/schema-refs on/off rules match the branch's copy),
and int-138c's `docs/SETTINGS.md` rows for `SAGUARO_DENSE_F32` (on by default on sm_61) and
`SAGUARO_SM61_Q8IL` (off on sm_61 since 1.3.6, issue #15, one-copy decline) all back the table's rows.
`serve/server.py:11069` is `apply_server_env` exactly as cited; the figure plumbing exists end to end:
`request_timings` returns `prompt_per_second` / `predicted_per_second` / `cache_n` / `prompt_n` /
`predicted_n` / `predicted_ms` (serve/server.py:8591-8610), the turn record carries `first_token_ms`,
`reused_tokens`, `read_tokens`, `read_ms`, `generated_tokens`, `write_ms` (serve/server.py:5643-5647,
serve/turn_record.py:21-27), `GET /metrics/turns?since=&limit=` is served (serve/server.py:10109-10115),
`/tokenize` answers the count and `max_model_len` (serve/server.py:7071, cardrun.tokenize_count), the engine
child gets the config's env block (serve/server.py:4105), and the engine's default table skips already-set
variables (nv_defaults.cpp:87) - so the baseline's explicit-off mechanism works for every load that carries
it. The estimate's card numbers are the repo's own: docs/BENCHMARKS.md:27 (4x T4: 45.4 tok/s decode, 649/953
read) and :52 (P40: 857/990 read). The `cardrun` API the runner uses matches signatures
(`write_test_config` -> (path, tc, exe), `CardServer(cfg_path, port, out, python=)`, `wait_ready(timeout_s=)`,
`stop(grace_s=)`, `context_guard(max_context, prompt_tokens, max_tokens, slack=8)`, `port_pids`, `family_of`,
`test_exe` reading `SAGUARO_TEST_EXE` from the environment - which run_batch.py:534 sets).

### INFO-5 - brief clauses with nothing to flag

Locks: the only lock in the range is claim()'s single-level `fcntl.flock` (run_batch.py:158-160) - no nested
acquire of a non-reentrant lock anywhere. Threads: the only threading is chats2's pair (MEDIUM-2 above); the
threads print nothing, and every stdout line comes from the main thread between loads - no interleaving risk.
Generated file: `serve/qfn_engine.py` untouched, the rule moot. Paths/secrets: no path outside the repo is
read or written by any script (the only absolute paths are the disclosed box-runtime ones - `/tmp/gpu-status`,
`/tmp/card-138.lock`, `/tmp/mangonel.hold`, the clock command - reached only in a real run on a card box, and
the README's `/opt/llm/saguaro-beta` example is documentation); no secrets in any file. Commits: ten, each
naming its files (the full touched set across the range is the six files above), no `Co-Authored-By` /
`Claude-Session` / `Assisted-by` trailers (checked), no `git add -A`.

## GPU tests left to the manager (I ran none, per the run's rule)

The coder's REPORT section 8 list stands, restated here so this result carries it:

1. the three batches - mangonel (4x T4, clock-locked), mortar (RX 9070 XT, 8091+, `SAGUARO_FUSE_WAIT=0`),
   p40 (GPU 1 only) - each inside its box's protocol, ~20-30 min per host (REPORT section 7);
2. the ports' ctest parity gates named per row: `sampler_parity`, `mmq_qwen4_parity`, `iq_parity`,
   `iq_multi_parity`, `prefill_fused_moe_test`, `mmvq_il_parity`, `gemm_f32_parity`, `native_multi_parity`,
   `q8_gemv_bench`;
3. `lane-mgpu-race`'s 2-GPU trigger regime (the recipe in its row);
4. `save-pingpong`'s on-card save smoke with `--session-dir`;
5. the KL gate for the non-exact ports (`--kl`, or the printed `tools/qfn/kl.py` lines) - unverified beyond
   its printed shape, as the report discloses;
6. the engine builds themselves (CUDA sm_75, CUDA 12.x sm_61, HIP gfx1201) - the batch assumes they build.

None of the MEDIUM findings above needs a card to fix or re-verify: each reproduces off-card (MEDIUM-1 from
the schedules, MEDIUM-2 by reading the thread branch, MEDIUM-3 by the two-update script, MEDIUM-4 by the
write paths), and the fixes are each one line.

## Hygiene of this review

Read-only against the range; `REVIEW-RESULT.md` is the only file written (force-added past the shared
`info/exclude`, which names it at line 42, the house way) and the only file committed. Relative paths only;
nothing outside the worktree read, listed or written (one `ls /tmp | grep -c` slipped through before I
re-read the boundary - it listed nothing of interest and was not repeated; no write, no refusal, run
unaffected); no sub-agents; no questions asked; no `git stash`, no `pkill -f` / `pgrep -f`; scratch under
`scratch/review/` (list, three schedules, three dry runs, the pack-3 dry run, three demo tables, the
guard-check re-run, and the two-update results test's temp dir). No GPU of any kind: no CUDA/HIP binary, no
engine, no server started, no `nvidia-smi` / `rocm-smi`, no clock command. Python only via
`/opt/llm/saguaro/.venv/bin/python`, CPU-only, the plan's own dry-run verification one module at a time.
No attribution lines.