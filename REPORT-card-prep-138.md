# REPORT-card-prep-138.md - the 1.3.8 card batch scripts (code + scripts only, host q4)

Run of 2026-12-13 in the worktree `saguaro-q1-card-prep-138`, on the tree at `cde67168cb` (1.3.7-rc1 +
slot-picture-saves).  Coder role: **no GPU of any kind** (no CUDA/HIP test binary, no engine, no nvidia-smi),
no sub-agents, no questions asked, relative paths only, nothing outside the worktree read, listed or written,
scratch under `scratch/`.  The plan is `PLAN-card-prep-138.md`; the deliverable is `bench/card-138/` - the
batch's scripts, dry-run off-card, with this report saying exactly what to run where and how long.

Nine commits, one per step, each naming its files (no `git add -A`), no attribution trailers.

## 1. What changed

| file | lines | what it is |
| --- | ---: | --- |
| `bench/card-138/ports.py` | 433 | **the table**: the 18 port rows, the three hosts and their protocols, and the load planner.  Data only - nothing is run |
| `bench/card-138/arms.py` | 368 | the arms: what each load measures, the prompts, the figures, the agreement/KL helpers |
| `bench/card-138/table.py` | 212 | the output: the per-host results table and the keep/drop rule |
| `bench/card-138/run_batch.py` | 583 | the runner: the protocol, the guards, the loads, the figures, the table |
| `bench/card-138/README.md` | 166 | the operator's page, including the run's disclosed deviations |

Nothing else in the tree changed.  No engine source, no serve source, no test, no doc outside `bench/card-138/`
was touched; `serve/qfn_engine.py` is untouched (the generated-file rule is moot - no engine code changed).

Commits: `60ecf29631` (the table), `65d557cb76` (the arms), `e28e48de63` (the output), `683df56720` (the
runner), `727c1e4ab1` (the README + `--dry-run` on the two scripts that run nothing), `622db46e3d` (the dry
run's table says PLANNED), `a10ab16bf9` (`--install`, the context guard, the dead names), `9c268c3604` (the
scheduler bug the dry run found), `4b7ceba039` (the time estimate from the repo's own card numbers).

## 2. The table, and where its rows came from

18 rows, and the plan's clause - "int-138c will add more rows - keep the script table-driven" - is the reason
the ports live in one list that the planner, the runner and the table all read: **a row is added by appending
a dict to `PORTS` in `ports.py` and nothing else changes.**

| source | rows |
| --- | --- |
| int-138a's `SWITCH-TABLE.md` | 4: `SAGUARO_MTP_DRAFT_PASSES`, `SAGUARO_LOOP_GUARD_HESITATION`, the `mtp_q4` / `spec_min_p` **run-config keys**, and the DFlash2 ring audit (no code) |
| int-138b's `REPORT-int-138b.md` section 3 | 11: `ple-reopen-hang`, `sampler-nan-temp`, `logit-bias-key`, `lane-mgpu-race`, `iq1s-shiftmask`, `SAGUARO_SCHEMA_REFS`, `convcache-publish`, `save-pingpong`, `session-ladder`, `q8v70-turing`, `SAGUARO_ZERO_COPY_COMBINE` |
| int-138c (already on that branch) | 2: `SAGUARO_SM61_Q8IL` (issue #15's one-copy decline), `SAGUARO_DENSE_F32` (issue #14's Qwen4 dense shapes) |
| the plan's placeholder | 1: `engram-table-bf16` |

The plan pointed at `/data/llm/saguaro-q1-int-138b/REPORT-int-138b.md` section 3 for the switch table, which
is outside this run's boundary.  The same table was read **from the git history**, which is inside it:
`saguaro/q1-int-138b`'s `REPORT-int-138b.md` (section 3, quoted row by row into the table's notes) and its
`SWITCH-TABLE.md` (int-138a's four rows), and `saguaro/q1-int-138c`'s two merge commits and their
`docs/SETTINGS.md` / `CHANGELOG.md` rows for the two sm_61 switches.  Copies of what was read are under
`scratch/card138/` (`REPORT-int-138b.md`, `SWITCH-TABLE-138b.md`).

Each row carries: its switch and its on/off values, **where the switch is read** (`engine` / `serve` /
`config` / `none`), the hosts it is graded on, whether it claims byte-equal answers, the env that must stand
on both arms (`zerocopy-combine` on mortar: `SAGUARO_FUSE_WAIT=0`), whether it may share a load, the parity
or ctest gate its own report names, and the note.

## 3. The one finding that shaped the schedule

**One load carries one environment.**  No env switch in this tree can be changed inside a running server or
engine process: `serve/server.py`'s `apply_server_env` (`serve/server.py:11069`) writes `os.environ` once,
before the server starts, and the engine reads its switches at start or at first dispatch (the int-138b
review's own INFO-1 makes the same point about a first-dispatch static).  There is no control command that
re-reads the environment (`serve/qfn_engine.py`'s command set has none), and no endpoint sets one.

So a **load** is one server start = one engine load, and the plan's "in ONE load where the switch is runtime
(several toggles per load)" is implemented as:

* the **baseline** load writes every in-scope switch's **off** value explicitly (the setup writes
  `SAGUARO_DENSE_F32` on, so an explicit off arm is owed) and carries the host's companions.  Every switch
  port's off arm and every no-switch port's single measurement ride it;
* an **on/<port>** load is the baseline plus that port's switch on;
* a **config/<port>** load is the baseline with the port's run-config keys / engine flags - a config is read
  at start, so it cannot share a load;
* a port whose companion must stand on both arms costs **no** extra load: its companion goes into every load
  of that host, which keeps every other port's A/B on that host valid too (it is constant across arms);
* **`--pack N`** is the "several toggles per load": the ports the table marks `independent` are switched
  together in one load - fewer loads, and each port's on-arm is then confounded with its chunk-mates, which
  the row says.  `--pack 1` (the default) keeps every A/B clean: k switched ports cost k+1 loads, not 2k.

Schedules as they stand (pack 1): **mangonel 6 loads** (baseline, `on/mtp-draft-passes`,
`on/loop-guard-hesitation`, `on/schema-refs`, `on/zerocopy-combine`, `config/mtp-q4-minp`), **mortar 4**
(baseline with `SAGUARO_FUSE_WAIT=0`, then the three on-loads), **p40 6** (baseline, three on-loads,
`config/mtp-q4-minp`).

## 4. The arms, and the figures

The plan's list, one entry each: `read8k` and `read32k` (the read's tok/s), `decode512` (a solo 512-token
greedy answer), `chats2` (two chats at once - the total and each chat's own), `resumed` (the **TTFT**, from
the turn record's `first_token_ms`, with the reused tokens the cache gave back).  Exactness is not a request:
the greedy answers' shas are compared across a port's off and on arms - byte equal for a port that claims
exact, `agreement()`'s common-prefix and first-difference report for one that does not - and the KL gate's
`tools/qfn/kl.py` commands are printed for the ports that do not, and run by `--kl`.

Every request is greedy (`temperature 0`).  The prompts are cut from this tree's own `docs/*.md` then
`CHANGELOG.md` (the source `bench/hy4/make_prompts.py` uses) with a fixed seed, so they are the same text on
every run and every host; the token count is **measured** through the server's own `/tokenize` at run time and
the body rescaled once, so the figure the row carries is the count actually sent.  Arms run in a **rotated**
order per rep (the plan's rotate-order clause).  Figures come from the answer's `timings` (serve/server.py's
`request_timings()`, the engine's own parsed DONE in llama.cpp's names) with `GET /metrics/turns?since=...`
for the TTFT and the reuse, wall time last - and every figure's `src` says which source gave it, because the
engine log's wording changes between releases (`docs/BENCHMARKS.md`).

The five minutes are checked twice and never hidden: `--max-arm-s` per request (default 300 s), `--max-min`
per load (default 5), and an over-budget run is marked `OVER BUDGET` in its record.

## 5. The keep/drop rule

`KEEP` = byte-equal **and** at least `--band` percent faster (the house rule: "default on only if exact AND
faster" - zerocopy-combine's report; int-138a's table: "every new switch defaults off unless its report
proved exact + faster").  `KEEP-NEUTRAL` = exact and inside the band.  `KEEP-SLOWER` = exact but slower, the
switch stays off.  `DROP-DIFFERS` = a difference on a port that claims byte-equal.  `NEEDS-KL` = the port
does not claim exact: the KL gate decides, and the batch never calls that a keep.  `NO-SWITCH` = no switch,
its figures ride the baseline.  `PLACEHOLDER` = the Engram-table arm.

## 6. Tests run (off-card, CPU only, one at a time)

The plan names no test module, so none was run; its own verification clause - "dry-run every script
(`--dry-run`) off-card" - is what was run, and it is the verification this folder's testable half has.

| what | result |
| --- | --- |
| `run_batch.py --dry-run` on all three hosts (mangonel, mortar, p40), against a scratch fixture config | rc 0 each; the protocol, the schedule, the estimate, the arms, the KL commands, the planned table and the keep/drop lines all print (`scratch/card138/dry-*.txt`) |
| `run_batch.py --dry-run --pack 3 --arms read8k,decode512` | rc 0 - the packing and the arm scoping both take |
| `ports.py --host <h> --schedule` on all three hosts | rc 0; 6 / 4 / 6 loads (`scratch/card138/schedule-*.txt`) |
| `ports.py --list` | rc 0; 18 rows - 11 from int-138b, 4 from int-138a, 2 from int-138c, 1 placeholder (`scratch/card138/list.txt`) |
| `table.py --host <h> --demo` on all three hosts | rc 0; the table's shape with dummy figures, including a `DROP-DIFFERS` and a `NEEDS-KL` row (`scratch/card138/table-*.txt`) |
| the guards, over a fake config and synthetic load records (`scratch/card138/guard_check.py`) | rc 0: the production-port and the config's-own-port refusals, mortar's 8091-and-up clause, the P40's GPU-1-only guard, the `--out`-inside-an-install refusal (fires on a fake install, passes in `scratch/`), the `--arms` name check, the estimate, the figures arithmetic over a synthetic load record and the verdict it produces |
| `python3 -m py_compile bench/card-138/*.py` | rc 0 |
| an AST scan for module-level names that are never read | clean after `a10ab16bf9` removed the two dead ones (`CORPUS_GLOBS`/`CORPUS_EXTRA`, `VERDICTS`); `ARM_NAMES` is read by `run_batch.py` |

**The dry run found a real bug** (`9c268c3604`): at `--pack 1` the planner built its on-loads from the ports
marked `independent=False` only, so a port the table marks independent (`loop-guard-hesitation`,
`schema-refs`) never got an on-arm - the schedule would have measured its off arm and nothing else, and its
row would have read `NOT-MEASURED` for a port that was in fact scheduled.  Fixed; the schedules above are the
fixed ones.

**Not run, and why:** no engine, no server, no card, no `nvidia-smi`/`rocm-smi`, no clock command, no
`/tmp` write.  The `--kl` path (which runs `tools/qfn/kl.py`) is therefore unverified beyond its printed
shape; it is the manager's gate and its failure is reported, never fatal.

## 7. What to run where, and how long

Everything below is the manager's, on the card boxes, inside each box's protocol.  Times are the dry run's
own estimates: the model load **assumed** at ~3 min (the dominant term, and the only figure not taken from
this repo's numbers) plus the arms at ~120 s from `docs/BENCHMARKS.md`'s own card rows - so **about 5 minutes
per load**, and the whole batch 20-30 min per host.

### mangonel - 4x Tesla T4 (sm_75), CUDA - 13 ports, 6 loads, ~30 min

    SAGUARO_TEST_EXE=<the beta install's saguaro-qfn> \
      ./bench/card-138/run_batch.py --host mangonel --config <the install's run config>

Protocol: the `CLAIM card-138: mangonel <date>` line in `/tmp/gpu-status`; production's model unloaded
through llama-swap (llama-swap itself stays up, `/tmp/mangonel.hold` holds the agents);
`sudo -n llm-gpu-clocks lock` before the first load and `unlock` after (the plan's clock-lock clause); the
batch on its own port (`--port`, default 8091), never production's; production back and the claim removed.
Grades: `mtp-draft-passes`, `loop-guard-hesitation`, `schema-refs`, `zerocopy-combine`, `mtp-q4-minp` (the
config-key port), plus the six no-switch ports' baseline figures and the `lane-mgpu-race` / `q8v70-turing`
recipes.

### mortar - RX 9070 XT (gfx1201), HIP - 9 ports, 4 loads, ~20 min

    ./bench/card-138/run_batch.py --host mortar --config <cfg> --port 8091

Protocol (the plan's clause): `CLAIM`, then **:8080 unloaded** (the `saguaro` service stopped only if it was
active), then the batch on **8091 and up**.  Every load of this host carries `SAGUARO_FUSE_WAIT=0` -
zerocopy-combine's companion, which must stand on both arms or the switch silently does nothing on gfx12 -
and that keeps every other port's A/B on this box valid too.  Grades: `mtp-draft-passes` (the HIP arm),
`schema-refs`, `zerocopy-combine`, plus the no-switch ports' baseline figures.

### Paul's P40 - Tesla P40 (sm_61), CUDA 12.x - 11 ports, 6 loads, ~30 min

    ./bench/card-138/run_batch.py --host p40 --config <cfg> --gpu 1

**GPU 1 only, never GPU 0** - the config's `gpu` must name exactly that one card and the batch refuses
otherwise.  Protocol: the `CLAIM` line in Paul's `/tmp/gpu-status`; only its production Qwen4 process stopped
(SIGTERM once its own log shows no request for 5 min; never llama-swap's unload API), re-checked before every
run because llama-swap may reload for an in-flight request.  Grades the two int-138c ports this box exists
for - `SAGUARO_DENSE_F32` (issue #14) and `SAGUARO_SM61_Q8IL` (issue #15) - plus `zerocopy-combine`,
`schema-refs`, `mtp-q4-minp` and the no-switch ports' baseline figures.  No clock lock on this box: its
figures carry the clock caveat.

### Scoping a load

`--arms read8k,read32k` / `--arms decode512,chats2,resumed` split a host's arms across two loads when a box's
real model load runs longer than the ~3 min assumption; `--only` / `--except` scope the ports; `--pack N`
trades cleanliness for loads on the ports the table marks independent.

## 8. The GPU tests left to the manager

1. the three batches above, one per host, inside each box's protocol (section 7's times);
2. the ports' own parity gates, which each table row's `gate` field names and which are **ctest**, not this
   batch: `sampler_parity`, `mmq_qwen4_parity`, `iq_parity`, `iq_multi_parity`, `prefill_fused_moe_test`,
   `mmvq_il_parity`, `gemm_f32_parity`, `native_multi_parity`, `q8_gemv_bench`;
3. `lane-mgpu-race`'s trigger regime (a 2-GPU box, the ling engine, 10-20 prompts back to back - the recipe is
   in its row);
4. `save-pingpong`'s on-card save smoke with `--session-dir`;
5. the KL gate for the ports that do not claim exact (`--kl`, or the printed `tools/qfn/kl.py` lines);
6. the engine build itself (CUDA sm_75, CUDA 12.x sm_61, HIP gfx1201) - the batch measures an engine that is
   assumed to build; a break there is worth a bug report before any figure is read.

## 9. Open questions and disclosed deviations

1. **The folder's place.**  The plan says `bench/card-138/` goes "under `/data/llm/bench`, not in the repo".
   This run's boundary is the worktree - no path outside it may be read, listed or written - so the folder is
   here, in the tree, at the same relative path.  Two consequences the manager should know: the scripts are
   versioned with the base they grade (a good thing), and a run from a dev tree measures the dev tree's
   `serve.server` unless `--install` points at the beta install (which is why `--install` exists).
2. **`docs/BENCHMARKING.md` does not exist** in this tree; `docs/BENCHMARKS.md` is the results document.  The
   plan's "interleave arms, rotate order" is implemented as the rotated arm order per rep; if a methodology
   document is meant to exist somewhere else, the rotation is the clause it would have named.
3. **The switch table's source** is outside the worktree; it was read from the git history instead (section
   2).  If int-138b's report on that box differs from the branch's copy, the table's notes are the ones to
   re-check.
4. **Issues #14 and #15 are not resolvable from this tree's docs** (the highest issue link here is #12/#13).
   They are carried as the plan names them - the two int-138c ports, `SAGUARO_DENSE_F32` and
   `SAGUARO_SM61_Q8IL`, both sm_61 - which is what the P40 row's `issues` field says.  If they name something
   else, the P40 row is the one to correct.
5. **int-138c's two rows are already in the table.**  The plan says int-138c "will add more rows"; the two
   that are already on that branch are here, and the rest are appended to `PORTS` the same way.  int-138c's
   `SAGUARO_DENSE_F32` has **no `docs/SETTINGS.md` row yet** (its own report records the landing owing it) -
   worth knowing before the docs gate is re-run on that branch.
6. **`mtp-draft-passes`' switch state moved under it.**  int-138a's table said `SAGUARO_MTP_DRAFT_PASSES` was
   "nowhere yet - the machinery only"; the `generate.cpp` wiring landed later (the batch-mtp-wiring fix,
   `a4f7638635`), which reads it default-off.  The row grades it as a live switch and says so.
7. **The five-minute clause against a real load.**  At the assumed ~3 min model load the arms fit inside five
   minutes per load, but the assumption is the only unmeasured figure in the estimate; a box whose load runs
   longer will mark its loads `OVER BUDGET` and should scope with `--arms`.  Which reading of "each run
   <= 5 min" the manager means - per request, per load, or per card session - is theirs; the batch enforces
   and reports all three.
8. **The KL run path is unverified off-card** (`--kl` runs `tools/qfn/kl.py`, which needs a card and the
   lead's prompt set).  Its printed shape is verified; its execution is the manager's.
9. **No test module.**  The plan names none, and the run's rule is to run only the modules the plan names, so
   the folder's CPU half is verified by the dry runs and the guard check instead.  A `test_card138.py` in the
   `tools/card_tests/` shape (the planner's schedule, the verdict rule, the figures arithmetic - all pure)
   would be a small follow-up if the manager wants it gated in CI.
10. **The Engram-table arm is a placeholder by the plan's own instruction** (`plans/later/engram-table-bf16`
    is not in this tree: there is no `plans/` folder).  Its row is listed, planned and printed, and never
    measured.

## 10. Hygiene

- Nine commits, each naming its files; no `git add -A`, no `git stash`, no `cd`, no sub-agents, no questions
  asked, no attribution trailers (`Co-Authored-By` / `Claude-Session` / `Assisted-by`).
- `serve/qfn_engine.py` untouched; no engine, serve, test or doc source outside `bench/card-138/` changed.
- No GPU of any kind: no CUDA/HIP test binary, no engine started, no `nvidia-smi` / `rocm-smi`, no clock
  command, no `/tmp` write - the dry run stops before any of them, and the claim/clock code paths are only
  reachable in a real run.
- Nothing outside the worktree was read, listed or written; the only absolute paths in the scripts are the
  runtime ones the box's own protocol names (`/tmp/gpu-status`, the clock command), and they are never
  touched here.  The switch table was read from the git history inside the worktree.
- `scratch/` (gitignored) holds the run's artifacts: `card138/` (the two reports read from history, the three
  dry runs, the three schedules, the three demo tables, the row list, the guard check, the fixture config and
  the fake install its refusal was proved against).
- `REPORT-card-prep-138.md` is force-added past the shared `info/exclude` (which names it at line 1217), the
  house way; `PLAN-card-prep-138.md` stays untracked.