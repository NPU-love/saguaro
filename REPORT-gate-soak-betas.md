# REPORT-gate-soak-betas.md — the release process run (code + docs, host mangonel)

Base: this worktree's branch `saguaro/q1-gate-soak-betas` at `cde67168cb` (the plan names saguaro/q1-rel-137,
v1.3.7-rc7 as the base; v1.3.7-rc7 `fcea245180` is a descendant of this HEAD, the worktree cut from the
lineage before it — noted, not rebased, the plan's work sits on the worktree's own base). Three numbered
steps, three commits, plus this report (force-added past the shared info/exclude that names REPORT-*.md at
line 1197, the house way; the PLAN stays uncommitted per the exclude at line 1196).

Ken's two rules (PLAN lines 1-2): (a) every RC that looks ready to go gets a 15-30 minute load test;
(b) it's not an rc until it's a possible release candidate that is getting tested out — early test builds are
betas now.

## 1. What changed

### Step 1 — NAMING (commit `1a5faa122d`)

Early test builds become **betas**: `vX.Y.Z-beta.N` (VERSION `X.Y.Z-beta.N`, gh prerelease). An **rc**
(`vX.Y.Z-rcN`) is only a build we would ship as-is if it passes. The flow is beta -> rc -> release.

- `tools/release_gate.py`:
  - `BETA_TAG` beside `RC_TAG` (the rc-only check at ~134) and `tag_kind(ref)` -> `"rc"` / `"beta"` / `""`.
  - **Record which kind ran**: every recorded row carries `"kind": tag_kind(ref)` — run_host's four rows
    (AWAY at a step's 254, AWAY unreachable, FAIL, PASS) and main's `--away` row.
  - **The release-ready check**: `release_plan` (`--release`) now (i) refuses a beta with the naming rule
    ("cut an rc from it, run the FULL gate — the soak step included"), (ii) refuses a non-tag ref naming both
    forms, and (iii) refuses an rc whose PASS rows lack a passed soak step (`soak_gaps`: every host that ran
    must carry `steps.soak == "PASS"`; a `--no-soak` quick re-check or a pre-soak record leaves a host in the
    gaps, named in the refusal). `table_text` gained a `release-ready:` line per prerelease ref
    (`release_ready_line`): yes / no — beta / no — gate not PASS / no — soak missing, by host. The same rule
    both ways.
  - The module docstring and the `ref` / `--release` help carry the flow.
- `saguaro.py --update --ref` and the VERSION parsing: **verified to already accept `-beta.N`** — the plan
  asked for a grep across saguaro.py, serve/, tools/, tests, and the only rc-only regex in those trees was
  release_gate.py's `RC_TAG` (fixed above). `checkout_ref` (saguaro.py:4052) checks out any ref through
  `git checkout` with no format validation; `installed_version` (saguaro_version.py:17) reads the VERSION
  line raw; the report step's version line and /health print it raw. `saguaro_version.RELEASE_TAG` and
  serve/update.py's `vtuple` stay **release-only on purpose**: a prerelease must never become the default
  update target (`latest_release_tag`) nor the dashboard's "release" channel — RELEASE-CHECKS.md's "the
  About/Update path offers prereleases only to installs on the beta channel — a production install never
  sees an rc" depends on it. A folder at a beta/rc tag reads as channel `commit` today at rc tags and keeps
  doing so (consistent, safe: its Update button offers nothing; the gate/manager move it with
  `--update --ref`). The one code change: `--ref`'s help (saguaro.py:14916) says a prerelease tag is any
  other ref. No serve/, tools/ or tests/ change was owed.
- docs: `docs/RELEASE-CHECKS.md`'s first rule is now the beta -> rc -> release flow in plain lines (and the
  tools table's `--release` row names the full-gate rule); `docs/UPSTREAM.md` §1 names both prerelease tag
  forms; `docs/SETUP.md`'s `--update --ref` bullet and Channels bullet name both forms, carry `1.3.7-beta.1`
  in the VERSION examples and the beta -> rc -> release sentence.
- `tools/test_release_gate.py`: `row()`'s default steps carry the soak step (the release-ready rule; the
  dedicated tests are step 3's). 109 tests OK.

### Step 2 — SOAK (commit `2bb3d3de64`)

The gate step **soak** — the plan's load test (Ken's rule (a)):

- **Brought over** `tools/qwen4/ckpt_reuse_bench.py` + `tools/qwen4/test_ckpt_reuse_bench.py` from
  `saguaro/q1-ckpt-reuse-workload` (`dafc2acdb3`), verbatim (this base lacked them), `git checkout` of the
  two named paths; its 17 tests pass here (section 3).
- `tools/release_gate.py`:
  - **When it runs** (`soak_wanted`): rc tags by default; `--soak` forces it on any ref (a beta's run);
    `--no-soak` skips it (a beta run, or a quick rc re-check — which then stays release-unready: step 1's
    rule). `--soak-min N`, allowed 15-30, default 20 (`SOAK_MIN_DEFAULT/LOW/HIGH`; `ap.error` outside, and
    `--soak` with `--no-soak` contradicts).
  - **A model step**: `MODEL_STEPS` gains `soak` — prod-clear around it (claim, in-flight wait, production
    stop, always-restore trap), Paul's agents held over ssh to mangonel, the Mac never wrapped, the win VM's
    card gate SKIPs it while nvidia-smi does not answer.
  - **The step** (`_step_soak`, bash; `_step_soak_win`, PowerShell): the install's own server started and
    stopped like the monitor/page steps (`_config_pick` / `_server_up` / `_server_down`); the model load
    waited for (`/v1/models` lists the model once loaded — it stays empty while it loads; bounded by
    `--start-timeout`); then `tools/qwen4/ckpt_reuse_bench.py` **in a loop** until the deadline
    (`--soak-min` x 60 s; a pass in flight always finishes): **concurrent conversations = the host's slot
    count + 2** (the config's `parallel` — the engine's `--batch` — plus 2, overloaded on purpose),
    **12K-token system prompts** (`--sys-tokens 12000`), **1.5K tool results** (`--turn-tokens 1500`),
    **5-40 s gaps** (`--gap-min 5 --gap-max 40`), **8 turns** (`--turns 8`), **1024-token answers**
    (`--max-tokens 1024`, `--timeout 1800`), each pass's traffic recorded (`--out pass-N.json`).
    **Plus the long answer** (the plan's "> 90 s, the long_answer_check step's prompt"): the
    `long_answer_check.py` `LONG_PROMPT` verbatim, thinking on, `max_tokens` 6000, non-streaming — started
    in the background before the loop so it decodes under the load; its verdict is the answer's own
    (`finish_reason` stop/length, long_answer_check's rule). `long_answer_check.py` itself is in the rc7
    lineage (`60efe78d1d`, metal-slot-watchdog) and not in this base — the prompt is carried, the tool is
    not (open question 2).
  - **PASS** = the bench's exit (no request error — it exits 1 on any) + every conversation finished
    (`soak_pass_verdict`: each pass's recorded traffic holds `convs x turns` requests, none in error — a
    failed request ends that conversation, the bench's own rule) + the engine log clean since the offset the
    step recorded (size before the load; `soak_stop_lines`: "no progress for" / FATAL / illegal / out of
    memory / signal — `killed by signal` and serve/server.py's four exit marks, the house set
    `tools/soak_report.py` reads) + the server still answering `/health` after the load.
  - **Report**: `soak_summary` — passes, total answers, pooled TTFT p50/p90 first-turn vs resume (the
    bench's nearest-rank rule) — printed by the step, beside each pass's own bench report.
  - The pass/fail parsing is **pure in release_gate.py** and the generated step's python calls it on the
    host (`sys.path.insert(0, "tools"); import release_gate`) the way the other steps import
    `config_names` / `page_check` — the beta install is a checkout of this tree, so gate and hosts read the
    verdict one way, and a candidate that broke a parser fails its own gate.
  - The install's own API key (when its config has one) rides a 0600 scratch file as Bearer (the bench's
    `--api-key-file`; the long answer reads the same file) — never printed, never in an echo, removed by the
    cleanup however the step ends. The production key handling is untouched.
  - It replaces the manual soak's bench `/data/llm/bench/soak-137rc7/load.sh` (the 12-13 soak) — outside
    the worktree, not read (open question 1).
- `docs/RELEASE-CHECKS.md`: the step list's item 8 (the soak, its numbers, its PASS), the prod-clear
  sentence now names all model steps (soak included), and the example block gained the beta line and the
  `--no-soak` quick-re-check line.
- `tools/test_release_gate.py` kept green (the step lists, the prod-clear / in-flight / Paul-hold / card-gate
  loops, the dry-run listings): 109 tests OK, the generated Linux soak script `bash -n` clean on every host.

### Step 3 — TESTS (commit `17e15e38de`)

`tools/test_release_gate.py` gained 23 tests (132 total), the plan's four:

- `SoakStep` (8) — the step's command building: the bench's loop with the plan's numbers and the
  `--soak-min` deadline at 15/20/30; the long answer (the prompt fragment, 6000, thinking on, the
  stop/length verdict, backgrounded before the loop); the server lifecycle (the stock start, the macOS
  setsid path, the group stop, the port check, the `/v1/models` load wait); the verdict wiring (the host's
  `import release_gate`, `soak_pass_verdict` / `soak_stop_lines` / `soak_summary`, the log offset + seek,
  the post-load health, the PASS line); the key's 0600 file and the no-`$KEY`-in-echo/comment scan; the
  rc-default / beta / `--soak` / `--no-soak` gating and `soak in MODEL_STEPS`; the win step's card gate,
  bench path, the four python files and its here-strings' balance.
- `SoakParsing` (4) — pass/fail parsing over **real engine-log lines** (the plan: "copy real engine-log
  lines"): `tools/test_soak_report.py`'s LOG (the "no progress for 30 s ... (issue #29)" watchdog line, the
  "killed by signal 6 (SIGABRT, Aborted)" death, "the engine had stopped (exit code 1); starting it again",
  "out of memory at the start") with `serve/test_server.py:3688`'s "an illegal memory access was
  encountered" and `serve/test_load_crash.py:62`'s "FATAL: could not allocate 61 GB" — all six fail; and
  the harmless look-alikes stay harmless (a done line's `(error, cancel=False)` end reason — the bench's
  verdict, not a log stop line; the batch stall detector's "stall 6200 ms" line — the other detector's; the
  session-is-up and stall-detector-on start-up lines). Plus `soak_pass_verdict` (clean / error / short /
  empty) and `soak_summary` (the pooled p50/p90, the error request counted not pooled).
- `TagRules` (5) — `tag_kind` over both forms and the look-alikes (`v1.3.7`, `main`, a sha, `v1.3.7-rc`,
  `v1.3.7-beta`, `v1.3.7-BETA.1`, ...); run_host's recorded rows carrying the kind (rc / beta / "");
  `soak_gaps` naming the hosts without a passed soak (and not the AWAY/FAIL ones); `release_ready_line`'s
  four shapes; the table's line.
- `ReleaseRefusesBeta` (3) — `--release` refuses a beta **even with a full passing table** (the naming rule
  in the refusal), an rc whose soak did not pass **by host**, and the same through `main --release` (exit 2).
- `SoakFlags` (3) — `--soak-min` 15-30 (the four bad shapes SystemExit; 15/20/30 dry-run clean with the
  deadline printed), `--soak`+`--no-soak` contradicting, the step following the flags in `--dry-run`.

## 2. Files

| File | Change |
|---|---|
| `tools/release_gate.py` | steps 1+2: both tag forms + kind recorded; the release-ready rule; the soak step (Linux + win) and its pure parsers; the flags |
| `tools/test_release_gate.py` | steps 1+2+3: kept green each step; the 23 dedicated tests (132 total) |
| `tools/qwen4/ckpt_reuse_bench.py` | new — brought over verbatim from `saguaro/q1-ckpt-reuse-workload` (`dafc2acdb3`) |
| `tools/qwen4/test_ckpt_reuse_bench.py` | new — its test module, brought over with it |
| `saguaro.py` | step 1: `--ref`'s help names the prerelease tags (no behavior change — verified, section 1) |
| `docs/RELEASE-CHECKS.md` | steps 1+2: the beta -> rc -> release first rule, the soak step's item 8, the examples |
| `docs/UPSTREAM.md`, `docs/SETUP.md` | step 1: both prerelease forms, the flow sentence, the VERSION examples |

`serve/qfn_engine.py` untouched (nothing under `engines/qfn/serve/` changed; the generated-file rule moot).
`scratch/ckpt_reuse_bench.py.ref` and `scratch/long_answer_check.py.ref` (the reference copies read from the
other branches while working) stay untracked under the gitignored `scratch/`.

## 3. Tests run and their results (CPU only, one module at a time, CUDA_VISIBLE_DEVICES empty)

- `python -m unittest tools.test_release_gate` — after step 1: **109 OK**; after step 2: **109 OK**; after
  step 3 (final): **132 OK** (0.7 s). The plan names this module; it was run after each step.
- `python -m unittest tools.qwen4.test_ckpt_reuse_bench` — **17 OK** (0.016 s): the brought-over tool's own
  module, run once to verify the bring-over.
- `py_compile` clean: `tools/release_gate.py`, `tools/test_release_gate.py`, `saguaro.py`,
  `tools/qwen4/ckpt_reuse_bench.py`, `tools/qwen4/test_ckpt_reuse_bench.py`.
- `bash -n` on the generated soak script: rc 0 (directly for mangonel; inside the module's
  SyntaxOfTheGeneratedScripts for every host x knob shape, soak included — the wrapped prod-clear + soak
  concatenation included).
- Direct smokes (inline, not test modules): `release_plan`'s beta / soak-gap / non-tag / branch refusals and
  the passing rc's commands; `tag_kind`'s table; the table's release-ready lines; the CLI's `--soak-min 10`
  / `31`, `--soak --no-soak` refusals (SystemExit) and `--soak-min 15/20/30` dry-runs; `--dry-run` step
  listings with and without soak; the bench's `--dry-run` with the soak's exact numbers (4 conversations x 8
  turns, 12000/1500/1024 tokens, uniform(5, 40) s gaps — the plan printed, no HTTP).
- **Not run** (the run rules: only the plan's named modules): `serve/test_update.py` and
  `tools/test_update_cli.py` (the only saguaro.py-adjacent tests — the change there is help text, no
  behavior), `tools/test_soak_report.py` (soak_report.py untouched; its LOG was read for the real line
  shapes, not run). `--dry-run` on the gate itself runs no ssh and no host step (the non-Linux pre-check is
  skipped by `--dry-run`), so nothing reached a host or a card.

## 4. GPU tests left to the manager (none run here — the cards serve other work)

1. **The soak step's first real runs** — the next rc's full gate on every host:
   `python tools/release_gate.py mangonel v1.3.X-rcN` (and mortar, paul, mac; the table, then
   `--release`). The step's whole path is card-bound: the prod-clear around it, the model load, the bench
   loop at slots+2, the long answer under load, the log scan. mangonel first (4x T4: the config's parallel
   + 2 conversations is the real overload), then mortar (HIP), Paul's box (with `/tmp/paul.hold`), the Mac
   (its own gate locally — the long-answer leg is exactly the 1.3.7-rc5 Mac failure case: the lone chat
   killed four times by issue #29's watchdog; a PASS there is the fix's field proof).
2. **A beta's gate** — `python tools/release_gate.py <host> vX.Y.Z-beta.N`: the gate runs without the soak
   (rc-only by default), the rows record `kind: beta`, and `--release vX.Y.Z-beta.N` refuses. Then the
   promotion path end to end: tag the beta's commit `vX.Y.Z-rcN` (VERSION bump), run the full gate on the
   rc, `--release` prints the commands.
3. **The win VM's soak** — SKIPs while nvidia-smi does not answer (today); its PowerShell body
   (`_step_soak_win`) is pinned as text only (no pwsh on this box) — its first run on a GPU-armed VM is the
   verification.
4. **The bench's ckpt figures on a real engine log** (informational, not gate verdict): the ckpt-reuse
   review's MEDIUM-1 (the engine log routing — a standard capture's `--engine-log` figures read 0 for two
   of the four) applies to the soak's per-pass bench reports the same way; the soak's PASS/FAIL does not
   depend on them (the verdict is the bench's exit, the recorded traffic and the stop-line scan).
5. Nothing else: no engine build was needed (no C++ touched), no CUDA/HIP binary exists in this change.

## 5. Open questions

1. **The replaced bench was not read.** `/data/llm/bench/soak-137rc7/load.sh` (the manual 12-13 soak the
   plan names as the reference) is outside the worktree; the run rules refuse it. The soak's shape is the
   plan's text (the numbers above are the plan's). If load.sh carried checks beyond them (a specific prompt
   or a timing bar), they are not carried — Ken's call whether anything from it should join the step.
2. **`long_answer_check.py` is not in this base.** It lives in the rc7 lineage (`60efe78d1d`,
   metal-slot-watchdog) and its step is not in this tree's gate. Only its `LONG_PROMPT`, its request shape
   (thinking on, max_tokens 6000, non-streaming) and its verdict rule (finish_reason stop/length; "a host
   that answers in well under the watchdog's limit passes trivially") are carried into the soak's long-answer
   leg. If metal-slot-watchdog merges later, the gate carries both a long-answer step and the soak's leg —
   harmless overlap; the soak's leg could then delegate to the tool.
3. **`--no-soak` for betas is a no-op as implemented.** The plan says "rc tags only by default" and
   "--no-soak for betas or a quick re-check": betas get no soak by default, so `--no-soak` on a beta changes
   nothing (it is harmless there); `--soak` forces one. If Ken meant betas to soak by default too, the rule
   is one line (`soak_wanted`: `tag_kind(ref) in ("rc", "beta")`) — the flags, the record and the
   release-ready rule stay as they are.
4. **"Signal line" read as the house's death-line shapes.** The plan's list ("no progress for" / FATAL /
   illegal / out of memory / signal) is implemented as: the watchdog's "no progress for", the words fatal /
   illegal / out of memory (case-insensitive, as soak_report reads fault words), and `killed by signal` +
   server.py's other three exit marks (a bare "signal" would false-positive on start-up lines). soak_report's
   broader fault words (error / non-finite / abort / refus) are deliberately **not** gate stop lines: "error"
   sits in every normal done line, the bench is the request-error verdict, and the plan's list is exact. A
   non-finite-logits line therefore does not fail the soak (the bench's answer verdicts cover the damage).
5. **A pass may outlast the deadline.** The loop checks the deadline between passes (a pass is
   conversations x 8 turns with 5-40 s gaps — minutes on a loaded host); the pass in flight always finishes,
   so the soak can run past `--soak-min` by at most one pass. The plan's "loop for N minutes" is read as
   "keep launching passes for N minutes".
6. **The seed is fixed** (the bench's default 11): every pass replays the same conversations, so later
   passes resume the same session files — sustained load on the reuse path's own traffic, which is the
   workload's design ("same seed, same traffic"). Per-pass diversity would be a `--seed` change per pass.
7. **A beta/rc-tag folder reads as channel `commit`** on the dashboard (as today at rc tags): its Update
   button offers nothing; the gate and the manager move it with `--update --ref`. Consistent with the
   existing rc behavior and with "a production install never sees an rc"; naming beta-tag folders as their
   own channel would be a serve/update.py `channel()` change — not owed by the plan.
8. **The worktree base vs the plan's base.** The plan names saguaro/q1-rel-137 (v1.3.7-rc7); this worktree
   sits at `cde67168cb`, an ancestor of the rc7 tag. The work sits on the worktree's own base as cut; if
   the branch is meant to carry the rc7 content (the gfx12 defaults, the RX 9070 XT crash fix), that is a
   rebase/merge for the manager — nothing in this change touches those files.

No GPU touched (no CUDA/HIP binary built or run, no engine, no nvidia-smi load); no sub-agents; no questions
asked; relative paths only (the one absolute path named is the house interpreter `/opt/llm/saguaro/.venv/bin/python`);
no cd, no git stash, no `git add -A` (named paths per commit, the REPORT force-added past the exclude);
scratch files under `scratch/` only.