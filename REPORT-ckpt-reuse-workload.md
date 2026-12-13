# REPORT-ckpt-reuse-workload.md

The plan (PLAN-ckpt-reuse-workload.md): a test workload that actually exercises
`SAGUARO_CKPT_LIVE_REUSE`, after the 12-12 07:06 PST A/B came back INCONCLUSIVE (ckpt_use 0 in the
reuse arm, 12 conversations x 3 turns, writes identical). Code-only, host mangonel; no GPU was touched
by this run - every GPU test is the manager's, listed in section 6.

## 1. What changed

Three commits, one per step of the plan (the plan's single paragraph read as: analyse -> tool ->
report), each a named-path commit:

1. `202c5bca80` - `scratch/ckpt-reuse/NOTES-firing-conditions.md` (force-added past the gitignored
   `scratch/`, `.gitignore:22`, the house way): the firing-conditions analysis with file:line, the
   answer to the A/B, and the log-line inventory (section 2 below).
2. `dafc2acdb3` - `tools/qwen4/ckpt_reuse_bench.py` (the workload + report, stdlib only) and
   `tools/qwen4/test_ckpt_reuse_bench.py` (the log parser's unit tests, 17 tests).
3. this report (force-added past the shared info/exclude that names `REPORT-*.md`, line 1147, the
   house way cf. `2f2ee357cd`); the PLAN stays uncommitted per both.

No engine code changed; `serve/qfn_engine.py` and `serve/server.py` untouched. Working material left
in the gitignored `scratch/ckpt-reuse/`: the prior A/B scripts recovered from this repo's history
(`prior_ckpt_reuse_ab.py`, `prior_agent_replay.py` from `e54e444304`'s `scratch/card-137/`, and
`hist_REPORT-ckpt-usage.md` from `2f2ee357cd`) - read-only references, not committed.

## 2. The firing conditions (the plan's first deliverable)

Full text with every file:line in `scratch/ckpt-reuse/NOTES-firing-conditions.md` (commit
`202c5bca80`); the essentials:

**What the switch does.** `SAGUARO_CKPT_LIVE_REUSE=1` (read at `engines/qfn/src/core/session_dir.cpp:142`)
turns on `live_reuse` in the session log's append pass: when a turn save writes a checkpoint-state array
(`kCkState`), the save compares that array's bytes against the chunks the file's PREVIOUS commit holds
as its live state (`kLiveState`, same image index and part - `engines/qfn/src/core/session_log.cpp:660-681`,
lookup at :661) and reuses them when equal (:676-679). Gated at `session_log.cpp:691` on
`reuse && log.checkpoint_live_reuse && kCkState`; `reuse` is `have` - the save extends an existing
readable file (:577-588, :724) - so compaction (`place(false, ...)`, :734) and a file's first save never
reuse. Pinned by `engines/qfn/src/core/session_log_test.cpp:302-332`.

**The request sequence that fires it**, per conversation, from the SECOND turn save on:

1. Turn N-1 ends; its turn save lands - the file's newest commit holds, as its live state, the running
   state at the end of turn N-1.
2. Request N arrives; the engine takes a checkpoint at the last `<|im_start|>` past the resume -
   `turn_at` (`engines/qfn/src/program/generate.cpp:26812-26816`: "a checkpoint there ... that
   checkpoint is the one it reuses"; taken at :27364-27365 solo, :21057-21058 + :21433-21450 batch).
   That checkpoint's state IS the state at the end of turn N-1 - byte-identical to the file's live state.
3. Turn N ends; its save writes the live state (new) plus the picked checkpoint. The default pick is the
   DEEPEST checkpoint (`session_dir.cpp:675` `deepest_checkpoint_only` +
   `engines/qfn/src/core/conversation_file.cpp:1266-1268`; `SAGUARO_CKPT_SPREAD` defaults off,
   `conversation_cache.hpp:75-81`), and with the defaults the message-start checkpoint is the deepest
   (decode takes no checkpoints; the periodic one needs `--prompt-cache-every`'s 16384 fresh tokens,
   `--prompt-cache-tail` and `SAGUARO_CACHE_MESSAGE_BOUNDARY` are off). Its state matches the file's
   live state -> ~118 MiB of state reused instead of written (`docs/SETTINGS.md:2382`).

Observable: the turn save line's "MiB already in its file" grows, "MiB written" drops
(`session_dir.cpp:696-704`, engine stderr under the `saguaro serve: session dir: ` prefix,
`generate.cpp:19495`).

**The plan's five candidates, answered:**

- **Turn save pending vs a live checkpoint** - THE breaker, and why the A/B wrote identical bytes. The
  serve path hard-codes a 120 s write-behind delay (`generate.cpp:19502-19504`; env override
  `SAGUARO_TURN_SAVE_DELAY_S`, `session_dir.cpp:145-148`). A conversation whose next request goes on in
  place before the save is due has its queued DELTA saves dropped (`TurnHold::begin`,
  `generate.cpp:13028-13031` -> `cancel_turn(track, "went on", only_deltas=true)`,
  `session_dir.cpp:608-627`, the `due > now && delta` test at :615; the first WHOLE capture is spared -
  it births the file). The file's live state stays a turn behind; the new message-start checkpoint no
  longer matches; the save re-bases on the file's last landed commit (`session_dir.cpp:636-642`,
  `generate.cpp:13226-13244`) and writes the state again. The 12-12 replay's 3-120 s pauses
  (`prior_agent_replay.py`'s defaults, carried by `prior_ckpt_reuse_ab.py`) are all under the 120 s
  delay: every delta save was dropped, nothing ever matched, both arms wrote the same. **Reuse needs the
  previous turn's save to have LANDED before the next one is written: gap > delay, or
  `SAGUARO_TURN_SAVE_DELAY_S=0` on both arms.** Also break it: a drop by the day's write budget or
  `SAGUARO_TURN_SAVE_MIN_TOKENS` (`session_dir.cpp:583-601`), a skip "the turn save before it did not
  land" (:641-642, :664), the first save of a conversation (no old file).
- **Eviction** - not a breaker by itself. A RAM-park eviction keeps the file and the chain; the return
  restores (`ckpt_use kind=ram`) and the next save extends the same file (track's path, else
  `supersedes`/`head_prefix`, `session_dir.cpp:648-660`). The first capture at the new place is a WHOLE
  capture - and it still reuses when the last landed save was the previous turn's. What breaks it: the
  FILE going away (folder-cap eviction) - the next save births a new file, nothing to compare against.
- **Resume after N s** - not a breaker; the resume is what the `ckpt_use` lines count
  (`generate.cpp:12835-12843`; the server's `sess_event=ckpt_use` at :25153 rewind, :25533 disk_live,
  :25606 disk_ckpt/slot_grid). It matters because a 2-slot host with 4-8 conversations forces the
  evictions the resumes come from, and the resume's TTFT is the figure the save policy moves.
- **Thinking stripped in the returned history** - a breaker. The stripped history's ids diverge at the
  previous reply's start; no in-place continuation (own-rewind path), the new save's states differ from
  the file's, the old tail becomes garbage. The engine saves the reply WITH reasoning (`live.swap(consumed)`;
  REPORT-ckpt-usage, history `2f2ee357cd`). The bench appends every reply EXACTLY as answered.
- **Tool-call gaps** - the gap itself is fine; its LENGTH against the write-behind delay decides (above).
  20-60 s gaps under the 120 s default drop every delta save: reuse never fires on the default policy.
- Deeper-checkpoint caveat: `SAGUARO_CKPT_SPREAD` on -> the spread set carries the newest message-start
  checkpoint too (`conversation_file.cpp:1249-1264`), reuse fires for its arrays; spread off and a turn
  reaching 16384 fresh tokens or `--prompt-cache-tail` -> the deepest is no longer the message-start one
  and the single-checkpoint pick does not match for that save.

**Why the A/B read ckpt_use=0.** `ckpt_use` counts checkpoint USES (takes-over), not save-side reuse.
12 conversations that stay in the RAM cache / slots never take over -> 0 whatever the switch does; the
save-side figures are the turn save line's MiB and the write-bytes floor. The new bench forces
takes-over (4-8 conversations on a 2-slot host) AND reads the save-side figures.

## 3. The tool

`tools/qwen4/ckpt_reuse_bench.py` - stdlib only, speaks HTTP to any `--url`, no GPU, no server of its
own. The replay: `--convs` (default 6, the plan's 4-8) conversations, one thread each, `--turns` turns
(default 4) with a seeded uniform(`--gap-min`, `--gap-max`) = 20-60 s tool gap between them, a
~`--sys-tokens` = 2000-token deterministic system prompt (the shared root), tool-result-shaped user
messages (~`--turn-tokens` = 400), every request streamed for its client-side TTFT (first content
delta), temperature 0. Same seed, same traffic for every arm. `--dry-run` prints the plan only;
`--report-only --requests <json>` re-reports recorded traffic without HTTP.

The report (the plan's four figures): **ckpt_use count** - the engine's stderr
`saguaro serve: ckpt_use kind=... sub=...` lines (generate.cpp:12837) by kind/sub, and the server's
`INFO sess_event=ckpt_use ... sess_why=...` (generate.cpp:25153/:25533/:25606) by why, plus the prior
A/B's human-line counts (qfn_engine.py:851-863); **session-file MiB written** - the turn save lines'
written / already-in-its-file / hashed / compared sums (session_dir.cpp:697), dropped/skipped/failed
counts (:585-601/:664/:713), the appended lines (:751), and with `--sessions-dir` the folder's exact
byte growth; **TTFT p50/p90 per resume** - first turns and resumes (turn > 1, the after-eviction
returns) separately; **re-read tokens** - the engine's own per-request figures: `RDONE ... new=`
(generate.cpp:27385/:28228) and `BRA <slot> 1 prompt=... reused=...` (generate.cpp:18497/:21664/
:22520), with the PP lines' `new_read=` sums alongside. The log files are read whole and unscreened
for time: give each arm a fresh log (a cardrun test copy's - the house rule).

The parsers are pure functions, each regex cited in a comment to its emitting printf.

## 4. The 2-arm A/B (the plan's second deliverable; <=10 min a arm)

On the 2-slot host (mangonel's Qwen4 config with 2 batch slots), one test copy per arm - fresh session
folder and fresh logs per arm, the cardrun house rule - arms interleaved A/B/A/B if a rep is repeated.
Both arms pin `SAGUARO_TURN_SAVE_DELAY_S=0` so the previous turn's save lands (section 2); the ONLY
difference between the arms is the switch:

```sh
# arm A (control) - start the test copy with, in its env:
#   SAGUARO_TURN_SAVE_DELAY_S=0   SAGUARO_CKPT_LIVE_REUSE=0
#   (2 batch slots, --session-dir <out>/control/sessions, log <out>/control/serve.log + engine log,
#    port 8092 - a test copy's port, never the production one)
/opt/llm/saguaro/.venv/bin/python tools/qwen4/ckpt_reuse_bench.py --url http://HOST:8092 \
    --convs 6 --turns 4 --gap-min 20 --gap-max 60 --seed 11 \
    --engine-log <out>/control/engine.log --serve-log <out>/control/serve.log \
    --sessions-dir <out>/control/sessions --out <out>/control/run.json

# arm B (reuse) - same test copy, env:
#   SAGUARO_TURN_SAVE_DELAY_S=0   SAGUARO_CKPT_LIVE_REUSE=1
#   (its own session folder + logs under <out>/reuse)
/opt/llm/saguaro/.venv/bin/python tools/qwen4/ckpt_reuse_bench.py --url http://HOST:8092 \
    --convs 6 --turns 4 --gap-min 20 --gap-max 60 --seed 11 \
    --engine-log <out>/reuse/engine.log --serve-log <out>/reuse/serve.log \
    --sessions-dir <out>/reuse/sessions --out <out>/reuse/run.json
```

Wall time: 6 conversations x 4 turns = 24 requests, 18 resumes; per conversation 3 gaps x ~40 s mean
= ~120 s of gaps plus 4 generations queuing on 2 slots - ~4-6 min a arm (`--turns 3` if the box wants
it shorter; the dry run prints the exact gap schedule and the wall floor).

**What a firing run looks like** (the reading):

- Arm B's turn save lines: "already in its file" GROWS on the second-turn-save-on per conversation
  (by the state size, ~118 MiB at the Qwen4-35B geometry) and "written" drops by the same; the run's
  `session_mib_written` ends up lower than arm A's for the same traffic - the switch's whole point.
  Arm A's lines show the state written every turn (the ~112 MiB/turn the CHANGELOG's 1.3.5 entry names).
- `ckpt_use` > 0 in BOTH arms (6 conversations on 2 slots force takes-over: kind=ram/disk/slot) - the
  figure the 12-12 A/B misread; it says the workload evicted and resumed, not whether reuse fired.
- Resume TTFT p50/p90: expected roughly equal between the arms (the switch moves write volume and
  compaction timing, not the read path); a large gap would point at the session folder, not the switch.
- Re-read tokens (RDONE new / BRA read): equal between the arms for the same traffic.

**If arm B shows no growth** (the firing conditions broken - check in this order): the turn save
dropped/skipped lines (delay not actually 0 on the arm, budget, min tokens); `ckpt_use` = 0 (no
evictions - the host is not really 2 slots, or the conversations fit); the deepest checkpoint is not the
message-start one (`SAGUARO_CKPT_SPREAD` on with a deep chain, `--prompt-cache-tail`, a turn over 16384
fresh tokens - `--turn-tokens` is 400 by default); the client stripping history (the bench does not -
it appends verbatim).

## 5. Tests run and their results (CPU only, one module at a time)

- `tools.qwen4.test_ckpt_reuse_bench` - the plan's log-parser unit test module: **17 tests, OK**
  (0.015 s), `CUDA_VISIBLE_DEVICES=` empty, `nice -n 19`,
  `/opt/llm/saguaro/.venv/bin/python -m unittest tools.qwen4.test_ckpt_reuse_bench -v` from the repo
  root. Coverage: every parser on its exact shape + a variant + junk (the ckpt_use line in three kinds,
  the turn save line delta + whole, dropped/skipped/failed, appended, RDONE/BRA/PP in their new and old
  field shapes, the sess_event family with extra fields, the three human lines); the two scans over a
  multi-line sample (the sums the report reads); the pure halves (nearest-rank percentiles, the seeded
  gap schedule's determinism and bounds, the filler/system/tool-message builders, the URL completion,
  `folder_bytes`); the dry run (rc 0, the plan's lines); the bad-shape exits (rc 2, refused before any
  HTTP); the report build/print and a `--report-only` round trip over a recorded traffic JSON.
  Temp folders under `scratch/ckpt-reuse/` (never /tmp), removed after.
- `py_compile` over both new files: OK. `--dry-run` smoke over the real CLI (4x3, no URL touched):
  rc 0, the plan printed (section 3's figures named).
- NOT run, and why: no engine code changed, so no C++ module was owed (the plan names none; the
  switch's own C++ test `session_log_test` is untouched here); the full serve/tools suites were not run
  (this run adds two files under `tools/qwen4/`, discovered by neither suite's named modules - the
  module itself was run directly as above). No GPU, no engine binary, no nvidia-smi, nothing outside
  the worktree read, listed or written.

## 6. GPU / card tests left to the manager

1. The 2-arm A/B of section 4 on the 2-slot Qwen4 host (engine runs, GPU) - the run that answers the
   plan's question; the reading rules are section 4's.
2. If arm B shows no reuse growth: the same run with `SAGUARO_TRACE` on the engine (the checkpoint
   trace lines, `generate.cpp:13982`/`:14018`) to settle which checkpoint the turn save picks, and a
   `--turns 6` leg (more turns per conversation = more chances for a landed-then-reused pair).
3. The parser over the production log, read-only, outside this run's rules:
   `/opt/llm/saguaro/.venv/bin/python tools/qwen4/ckpt_reuse_bench.py --report-only --requests <any
   recorded run.json> --engine-log /opt/llm/saguaro/saguaro-qwen4-35b-a3b-ud-q4_k_xl.log` - the
   fixtures are reconstructed (section 7's first question); a production-log pass confirms or corrects
   them.

## 7. Open questions

1. **The plan's log was not read.** `/opt/llm/saguaro/saguaro-qwen4-35b-a3b-ud-q4_k_xl.log` is outside
   the worktree and the run rules refuse it; it is in neither the worktree nor its git history (searched
   - the same finding the rc1-soak runs recorded, `e43bc40392`/`5147313c03`). The parser's fixtures are
   reconstructed from the engines' printf format strings (every one cited in the test's comments) and the
   in-tree test fixtures that pin the same shapes from real runs (`serve/test_read_rate.py:373`'s BRA
   line is the live log's). If the deployed engine's line shapes differ (an older build), the parsers
   need extending - section 6's item 3 settles it.
2. **The 12-12 A/B's arm envs are inferred**, from the prior scripts in this repo's history
   (`e54e444304`'s `scratch/card-137/ckpt_reuse_ab.py`: policies delay120 vs delay120reuse, the
   3-120 s pauses) - the run itself is outside this worktree. The diagnosis (section 2) explains
   "writes identical" exactly if the arms ran delay 120 with pauses under it; the manager should confirm
   the arms' actual envs.
3. **Production firing rate.** The switch fires only when a turn's save lands before the next one is
   written. The 120 s delay was chosen for mangonel's real traffic (`generate.cpp:19502-19503`, the
   save-tuning replay of 12-11); whether real agent gaps exceed 120 s decides how often reuse fires in
   production without `DELAY_S=0` - the production log (question 1) would answer it (the turn save
   dropped "went on" lines against the landed ones).
4. **Request-level correlation.** The engine's `ckpt_use` lines carry no request id, so a resume's TTFT
   cannot be joined to its `ckpt_use` line from the logs alone; the bench reports the counts and the
   TTFTs side by side and leaves the join to the reader (the run's request list has the times).
5. **The bench cannot verify the host's shape.** It speaks HTTP only; the 2-slot config, the session
   folder and the logs are the runner's setup (section 4's comments). A host with more slots simply
   shows fewer takes-over - `ckpt_use` would drop toward 0 and the save-side figures remain valid.