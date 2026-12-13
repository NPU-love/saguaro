# bench/card-138 - the 1.3.8 card batch

The card batch for the 1.3.8 ports: **one engine build of the beta install**, every port's env switch A/B'd
on it, the plan's arms measured in each load, and **one results table per host plus a keep/drop line per
port** out.  Written to `PLAN-card-prep-138.md`; the run's record is `REPORT-card-prep-138.md`.

    ./bench/card-138/run_batch.py --host mangonel --config CFG.json --dry-run   # the plan, nothing run
    ./bench/card-138/ports.py --host p40 --schedule                             # the loads, and why
    ./bench/card-138/table.py --host p40 --demo                                 # the output's shape

Nothing here touches a GPU.  The scripts are the manager's card-box tools; the worktree run that wrote them
built nothing, started no server and ran no engine (the plan's own clause, and the box's rule).

## The four files

| file | what it is |
| --- | --- |
| `ports.py` | **the table**: the ports, their switches, the hosts, and the load schedule.  Data only.  int-138c appends rows here and nothing else changes |
| `arms.py` | the arms: what each load measures, how the prompts are built, what a figure is |
| `table.py` | the output: the per-host table and the keep/drop rule |
| `run_batch.py` | the runner: the protocol, the guards, the loads, the figures, the table |

## The ports, and where each row came from

The batch's ports are the 1.3.8 integration's, read from the integrations' own records:

* **int-138a** (`SWITCH-TABLE.md` on that branch): `SAGUARO_MTP_DRAFT_PASSES`, `SAGUARO_LOOP_GUARD_HESITATION`,
  the `mtp_q4` / `spec_min_p` **run-config keys** (not env), and the DFlash2 ring audit that has no code;
* **int-138b** (`REPORT-int-138b.md` section 3, "The switch table (for the manager's card batch)"): the eleven
  merges - `ple-reopen-hang`, `sampler-nan-temp`, `logit-bias-key`, `lane-mgpu-race`, `iq1s-shiftmask`,
  `schema-refs`, `convcache-publish`, `save-pingpong`, `session-ladder`, `q8v70-turing`, `zerocopy-combine`;
* **int-138c** (already on that branch): `SAGUARO_SM61_Q8IL` (issue #15's one-copy decline) and
  `SAGUARO_DENSE_F32` (issue #14's Qwen4 dense shapes) - the two ports Paul's P40 exists to grade;
* the **Engram-table speed arm**, a placeholder: the plan names `plans/later/engram-table-bf16`, which this
  tree does not carry (there is no `plans/` folder), so the arm is listed, planned and printed and **never
  measured** - its row says `PLACEHOLDER`.

A row is added by appending a dict to `PORTS` in `ports.py`; the planner, the runner and the table all read
it from there.  Each row carries its switch, its on/off values, where the switch is read, the hosts it is
graded on, whether it claims byte-equal answers, the env that must stand on both arms, whether it may share a
load, the parity/ctest gate its own report names, and the note.

## The hosts, and the protocol each one's own records state

| host | what it is | the protocol |
| --- | --- | --- |
| **mangonel** | 4x Tesla T4 (sm_75), CUDA | claim in `/tmp/gpu-status`; production's model unloaded through llama-swap (llama-swap stays up; `/tmp/mangonel.hold` holds the agents); **clock-locked** - `sudo -n llm-gpu-clocks lock`, unlocked at the end (the plan's clause); the batch's own port |
| **mortar** | RX 9070 XT (gfx1201), HIP | claim; the `saguaro` service stopped only if it was active; **:8080 unloaded**; the batch on **8091 and up** (the plan's clause) |
| **Paul's P40** | Tesla P40 (sm_61), CUDA 12.x - **GPU 1 only, never GPU 0** | claim in Paul's `/tmp/gpu-status`; only its production Qwen4 process stopped (never llama-swap's unload API), re-checked before every run; issues **#14** and **#15** are the two ports this box grades |

The batch never uses production's port, never writes into an install (`--out` inside one is refused), and
only ever **reads** the run config: the test copy's log, session folder and learned-state files all move
under `--out` (`tools/card_tests/cardrun.py`), and a copy that would still write into the install is refused
before it starts.

## A load, and why the schedule looks like this

**A load is one server start = one engine load, and one load carries one environment.**  No env switch in
this tree can be changed inside a running server or engine process: `serve/server.py`'s `apply_server_env`
(`serve/server.py:11069`) writes `os.environ` once, before the server starts, and the engine reads its
switches at start or at first dispatch.  So:

* the **baseline** load writes every in-scope switch's **off** value explicitly (the setup writes
  `SAGUARO_DENSE_F32` on, so an explicit off arm is owed) and carries the host's companions; every switch
  port's off arm and every no-switch port's single measurement ride it;
* an **on/<port>** load is the baseline plus that port's switch on;
* a **config/<port>** load is the baseline with the port's run-config keys / engine flags - a config is read
  at start, so it cannot share a load;
* a port whose companion env must stand on both arms (`zerocopy-combine` on mortar: `SAGUARO_FUSE_WAIT=0`)
  costs **no** extra load: its companion goes into every load of that host, which keeps every other port's
  A/B on that host valid too.

**"Several toggles per load" is `--pack`.**  With `--pack N` the ports the table marks `independent` are
switched together in one load - fewer loads, and each port's on-arm is then confounded with its chunk-mates,
which the row says.  `--pack 1` (the default) keeps every A/B clean: k switched ports cost k+1 loads instead
of 2k, because the baseline is shared.

## The arms

| arm | what it measures | the figure |
| --- | --- | --- |
| `read8k` | an ~8K-token prompt read, 8 tokens written | the read's tok/s (`prompt_per_second`) |
| `read32k` | a ~32K-token prompt read, 8 tokens written | the read's tok/s |
| `decode512` | a solo 512-token greedy answer | the decode's tok/s (`predicted_per_second`) |
| `chats2` | two chats at once (concurrent, different prompts) | the total tok/s and each chat's own |
| `resumed` | a resumed turn: turn 1, then the same conversation with a follow-up | the **TTFT** (the turn record's `first_token_ms`) and the reused tokens |
| *(exactness)* | not a request: the greedy answers' shas compared across a port's off and on arms | byte equal, or the first difference |

Every request is greedy (`temperature 0`) - the arms compare settings.  The prompts are cut from this tree's
own docs (`docs/*.md`, then `CHANGELOG.md`, the source `bench/hy4/make_prompts.py` uses) with a fixed seed,
so they are the same text on every run and every host; the token count is **measured** through the server's
own `/tokenize` at run time and the body rescaled once, so the figure the row carries is the count actually
sent.  Arms are run in a **rotated** order per rep (the plan's rotate-order clause), so a drift over a load
does not land on one arm every time.

A port that claims byte-equal answers is gated by the greedy compare; a port that does not gets the
**agreement** report (the common prefix and the first difference) plus the **KL gate's** `tools/qfn/kl.py`
commands, printed with the row and run by `--kl`.  The KL needs the lead's own prompt set and a card, so it
is the manager's gate: the batch's speed and agreement figures stand either way.

## The keep/drop rule

| verdict | when |
| --- | --- |
| `KEEP` | byte-equal answers **and** at least `--band` percent faster on decode - the house rule for a switch that may move its default ("default on only if exact AND faster") |
| `KEEP-NEUTRAL` | exact, and inside the band: nothing to change, it stands as shipped |
| `KEEP-SLOWER` | exact, but more than the band slower: the switch stays off, the figure is the reason |
| `DROP-DIFFERS` | the answers differ on a port that claims byte-equal: a bug, not a tuning difference |
| `NEEDS-KL` | the port does not claim exact: the KL gate decides; the batch never calls this a keep |
| `NO-SWITCH` | the port has no switch: nothing to A/B, its figures ride the baseline load |
| `PLACEHOLDER` | the Engram-table arm |

## Running it

On the card box, inside the box's protocol (`--dry-run` prints it in full):

    # mangonel - the sm_75 ports, clock-locked
    SAGUARO_TEST_EXE=/opt/llm/saguaro-beta/build-cuda/saguaro-qfn \
      ./bench/card-138/run_batch.py --host mangonel --config /opt/llm/saguaro-beta/saguaro-qwen4-*.json

    # mortar - the HIP ports, on 8091+
    ./bench/card-138/run_batch.py --host mortar --config CFG.json --port 8091

    # Paul's P40 - GPU 1 only; scope the arms if the box's real load runs past the assumption
    ./bench/card-138/run_batch.py --host p40 --config CFG.json --gpu 1

The server is started from the **install** (`--install DIR`, default: the tree this script lives in), because
`cardrun`'s working directory and its state guards read the install's root: a copy of this folder inside the
beta install measures the install, and a run from a dev tree with `--exe` (or `SAGUARO_TEST_EXE`) pointing at
the install's engine measures that engine.

`--dry-run` on any of them runs nothing: no card, no server, no engine, no `/tmp`, no clock command.

**Time.** The estimate is printed before anything runs: the model load (**assumed** ~3 min - it is the
dominant term and the only figure in the estimate that is not measured from this repo's own numbers) plus the
arms (~120 s, taken from `docs/BENCHMARKS.md`'s own rows for these cards: the 4x T4 row reads 8K at 953
tok/s and decodes at 45.4 tok/s, the single P40 row reads 8K at 990 tok/s).  That lands a load at about the
plan's five minutes, and a load or an arm past it is marked `OVER BUDGET` rather than hidden - an over-budget
figure is still a figure, but the manager must know.  `--arms` scopes a load when a box's real load runs
longer than the assumption (a bigger model, a cold cache, a shared card): the reads are the expensive arms,
so `--arms decode512,chats2,resumed` is the cheap half and `--arms read8k,read32k` the expensive one.

## What is left to the manager (the GPU list)

Everything in this folder is CPU-side and was run that way.  On a card:

1. the three batches above, one per host, inside each box's protocol (the times above);
2. the ports' own parity gates, which the table's `gate` field names per row and which are **ctest**, not
   this batch (`sampler_parity`, `mmq_qwen4_parity`, `iq_parity`, `iq_multi_parity`, `prefill_fused_moe_test`,
   `mmvq_il_parity`, `gemm_f32_parity`, `native_multi_parity`, `q8_gemv_bench`);
3. `lane-mgpu-race`'s trigger regime (a 2-GPU box, the ling engine - the recipe is in its row);
4. `save-pingpong`'s on-card save smoke with `--session-dir`;
5. the KL gate for the ports that do not claim exact (`--kl`, or the printed `tools/qfn/kl.py` lines).

## Disclosed

* The plan says `bench/card-138/` goes "under /data/llm/bench, not in the repo".  This run's boundary is the
  worktree - no path outside it may be read, listed or written - so the folder is here, in the tree, at the
  same relative path.  Keeping it in the tree also versions the scripts with the base they grade.
* `docs/BENCHMARKING.md`, which the plan says to read first, does not exist in this tree; `docs/BENCHMARKS.md`
  is the results document.  Its interleave/rotate clause is implemented as the rotated arm order per rep.
* The switch table's source (`/data/llm/saguaro-q1-int-138b/REPORT-int-138b.md` section 3) is outside the
  worktree; the same table was read from the git history (`saguaro/q1-int-138b`'s `REPORT-int-138b.md` and
  `SWITCH-TABLE.md`, and `saguaro/q1-int-138c`'s two merges), which is inside it.
* Issues #14 and #15 are not resolvable from this tree's docs (the highest issue link here is #12/#13); they
  are carried as the plan names them - the two int-138c ports (`SAGUARO_DENSE_F32`, `SAGUARO_SM61_Q8IL`) -
  which is what the P40 row's `issues` field says.