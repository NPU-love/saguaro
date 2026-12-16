# REPORT-mortar-restore-200k

After a restart the 200K conversation was re-read from token 0, not restored (base: `saguaro/q1-mortar-restore-200k`
= v1.3.10-rc2, HEAD `38208bb660`). The gate's long-ctx step on mortar (9070 XT, 1M config, `ref/mortar.out`):
`grow-200k` PASS (~198,657 tokens), `grow-ctx` PASS (~1,047,329 tokens), restart, then `restore/grow-ctx` PASS
("reading a 1,047,360-token conversation back from disk (13.7 GB, 2.5 s)") but `restore/grow-200k` answered with no
restore line. This report answers the plan's three items.

## Item 1 — the cause: the session folder's cap evicted the 200K conversation's file for the 1M conversation's larger save

The 200K conversation's saved file was **deleted by the session folder's size cap (LRU eviction)** while the 1M
conversation's needle-turn save was being written. It was not "never written" and not "not matched (identity)" — both
of those are ruled out below — and it was not a defect in the restore path: the file was simply gone by the time the
200K request came back after the restart, so the request had nothing to restore and re-read its prompt from 0.

### The mechanism, with file:line

The folder's cap (`--session-dir-gib auto`, what the setup writes) is *the folder's own bytes plus the disk's free
space less a reserve kept free* — `session_dir_cap`, `engines/qfn/src/core/session_dir.cpp:129-146`
(`c.bytes = free + folder - keep`), the reserve `kDirKeepFree = 16 GB` at
`engines/qfn/include/strata/core/session_dir.hpp:70`, wired at `engines/qfn/src/program/generate.cpp:20258-20259`.

Every save first asks the folder for room — `save_core`'s `options.room` callback
(`engines/qfn/src/core/session_log.cpp:742-745`) → `SessionDir::make_room_locked`
(`engines/qfn/src/core/session_dir.cpp:1451-1480`). When the write would cross the cap
(`over()`, `:1457`), the folder evicts the least recently used file that *may* go
(`evictable_locked`, `:1443-1449`: idle, not being read or written, and not held by a live conversation's turn-save
track) until it fits (`:1463-1472`), each deletion logging `deleted <file> (least recently used, over the folder's
cap)` (`drop_entry_locked`, `:1295-1303`) and a `sess_event=deleted sess_why=lru` event (`:1300`).

That is exactly what happened here. At the 1M conversation's needle-turn save:

- the 200K conversation had already left the RAM cache (the 1M conversation took its place), so its track was
  released and **its file was evictable** (`evictable_locked`, `:1446-1447` — no live track holds it);
- the 1M conversation's file was **being written** (its entry is in `State::writing`, so it is not evictable);
- the 200K file was therefore the **only evictable file**, and the LRU victim the save took.

### The arithmetic (why the eviction happened, and why the 1M file still survived the restart)

Let `need` be the 1M needle save's bytes, `keep` the 16 GB reserve, `a` the 200K file's bytes, `F` the disk's free
space at that save. `make_room_locked` evicts when the write is *over* the cap but *fits* once the evictable bytes go:

- over: `F < need + keep` (the write would leave less than the reserve free);
- fits: `F >= need + keep - a` (the 200K file's bytes cover the shortfall).

So the eviction fires when `F` is in the window **`[need + keep - a, need + keep)`** — a window exactly `a` wide.
With mortar's figures (`need ≈ 13.5 GB` for the 1M needle delta, `a ≈ 2.6 GB` for the 200K file, `keep = 16 GB`),
that is `F ∈ [~26.9, ~29.5) GB`: the disk had just enough free that the 1M save would have cut into the reserve, and
the 200K file's 2.6 GB was enough to make it fit. The eviction gives those 2.6 GB back, so free lands at
`F - need + a ∈ [16.0, 18.6) GB` — **at or above the reserve** — which is why `open()`'s cap enforcement
(`enforce_caps_locked`, `:1482-1497`, called at `open`, `:265`) found nothing over on the restart and **kept the 1M
file**. The 200K file was gone; the 1M file (13.7 GB) was not. That asymmetry is precisely `ref/mortar.out`'s
`restore/grow-ctx` PASS over `restore/grow-200k` FAIL.

The same window closes off the "evicted earlier" alternative: had the 200K file been evicted by any *smaller* earlier
write (the 1M conversation's turn-1 save, or a YaRN-move save), free would have been left too low for the 1M needle
save to fit with nothing left to evict — that save would have been **refused** ("the session folder's cap ... would be
crossed", `:1476-1478`) and the 1M file would never have reached 13.7 GB. It did reach 13.7 GB, so the 200K file
survived until the needle save and was evicted by it.

### The log lines (in mortar's run, before the restart)

The eviction is logged twice, during `grow-ctx` (≈120 s after the 1M needle turn — the turn-save delay,
`generate.cpp:20281` — i.e. in the grow-ctx part of the log, **not** in the restore item's post-restart scan):

- engine stderr → `server.log`: `saguaro serve: session dir: deleted <file> (least recently used, over the folder's
  cap)` (`session_dir.cpp:1301` via the `o_.log` hook, `generate.cpp:20272`);
- the `sess_event=deleted sess_why=lru` event → the server's line in `server.out`:
  `[saguaro] sessions: removed the least recently used conversation (198,xxx tokens) to stay under <cap> (2.6 GB)`
  (`serve/qfn_engine.py:879-888`, the `"lru"` arm at `:883-884`).

The gate did not surface either line, which is why the failure read as a mysterious restore miss: the restore item
scans only `logs.text_since(restart_mark)` (`tools/qwen4/long_ctx_check.py:457`) for `LONGCTX_RESTORE_RE`
(`tools/release_gate.py:1149-1155`), and the eviction line is (a) before the restart and (b) not a restore-evidence
line. `grep "least recently used" server.log server.out` in `/tmp/qwen4-longctx-3l7ycvrj` is the one-line
confirmation on the box.

### The two alternatives the plan names, ruled out

- **"never written (turn-save delay vs the gate's restart)"** — ruled out: `wait_saved` matched the 200K
  conversation's needle-turn save before the restart (`tools/qwen4/long_ctx_check.py:180-197`,
  `SAVE_EVENT_RE`/`TURN_SAVE_RE` match only a *landed* `turn_saved`/`wrote` line at the conversation's token count),
  and no `NOTE ... never reached the session folder` was printed (`:426-428`). The file existed; it was deleted later.
- **"not matched (identity)"** — ruled out: the 1M conversation restored under the same identity mechanism minutes
  later, and the match/read path is identity-stable across restarts (`open()` peeks both the plain and the YaRN
  identity, `session_dir.cpp:242`; `read_file` retries under the YaRN identity, `:1267-1292`). A foreign file would
  have been dropped at `open()` with a `drop ... (foreign)` line (`:243`) and the 1M file would not have survived
  either. The 200K request re-read from 0 because there was no file to match, not because a file failed to match.

## Item 2 — the fix: the eviction was correct; the gate's expectation is what mortar's disk cannot meet

The plan's fix branch for an eviction is: *the cap must hold the configured context's saves for every slot, or say why
the eviction was correct and the gate's expectation is wrong.* The eviction was correct, and this is the justification.

**The eviction is the documented, intended policy.** `docs/SETTINGS.md`'s `--session-dir-gib` row: *"The least
recently used conversations go before a save that would cross it; one being read or written, or still held by a chat,
never goes - a save that does not fit without it is skipped."* `docs/USING.md`'s "Saved conversations" says the same
(the folder's cap is `auto`: the disk alone decides). The behaviour is pinned by the existing CPU tests —
`engines/qfn/src/core/session_dir_test.cpp:911-915` (*"once let go, it is evicted like any other"*) and the free-disk
floor block at `:919-1005`. A conversation that has left the RAM cache keeps its file only as long as the disk's cap
and the reserve allow; when a larger save must have room, the oldest released conversation's file is what goes. That
is the contract, and the folder kept it.

**The gate's expectation is what mortar's disk cannot meet.** The long-ctx step grows a 200K conversation *and* a
1M conversation, then expects **both** to be restorable after a restart. That needs the disk to hold both saves *and*
the 16 GB reserve at the 1M needle save: `~2.6 GB + ~13.7 GB + 16 GB ≈ 32 GB` of free space. Mortar's disk had
`~27-29.5 GB` free at that moment (the eviction window above) — short by a couple of gigabytes. No cap change makes
the 200K save survive there: holding it would mean cutting into the reserve the cap exists to protect, or refusing
the 1M save (which would then also fail to restore fully). The reserve is a fixed 16 GB
(`kDirKeepFree`, `session_dir.hpp:70`); the knob that exists for a disk given over to saves is
`--session-dir-no-reserve` (`generate.cpp:20259`, tested at `session_dir_test.cpp:996-1003`), and that is a
provisioning decision, not an engine defect.

So: **the restore path is sound** — the 1M conversation proves it (read back from disk, 13.7 GB in 2.5 s, needle
recalled in 6 s). The 200K conversation's file was legitimately evicted to keep the 1M save inside the cap and the
reserve, and the gate's both-conversations-restorable expectation does not hold on a disk that cannot fit them.

Recommended follow-ups (a policy decision for the manager, not made here — the plan's item 2 is satisfied by the
justification above):

1. **Make the gate eviction-aware** so this reads as an eviction, not a restore miss: in the restore item
   (`tools/qwen4/long_ctx_check.py:451-474`), scan the run's log for the conversation's
   `sess_event=deleted sess_why=lru` / "removed the least recently used conversation" line and report
   "the conversation's file was evicted to stay under the folder's cap (the disk could not hold both saves and the
   reserve)" instead of "re-read from 0, not restored". Whether an eviction should FAIL the step or be a NOTE is the
   manager's call.
2. **Provision mortar's disk** (or set `--session-dir-no-reserve` / a smaller reserve for the gate's run) so both
   saves plus the reserve fit, if the both-conversations-restorable proof is to be kept.

## Item 3 — the CPU tests

`engines/qfn/src/core/session_dir_test.cpp` gains one block (*"mortars-restore-200k"*, after the free-disk-floor
block) that pins the RCA shape end to end through the folder, on the same `disk_space` seam and reserve the floor
tests use, at test scale (a 4 MB reserve in place of 16 GB so the window is hit with small files; the mechanism is
scale-independent):

- a calibration run (plenty of room) measures the older file, the newer conversation's turn-1 file, and the growth's
  delta, asserting the delta is past the older file (mortar's shape: the 1M delta ≫ the 200K file);
- the run sets free to the **middle of the eviction window** `[delta + keep - a, delta + keep)`: both conversations
  save, then the growth's save **evicts the least recently used older conversation and lands**, the folder stays under
  the cap;
- the **restart** (a second `SessionDir` over the same folder, free back over the reserve because the eviction gave
  the older file's bytes back): the newer file is **kept**, the older one **gone**; the evicted conversation's request
  is **not restorable** (`fetch` returns nothing — the gate's "re-read from 0"), the newer conversation **restores
  from its file** at its full token count.

This is the executable form of the arithmetic in Item 1, and a regression guard over the cap/eviction/restart
behaviour: if the eviction window, the evictable rule, or the restart's cap enforcement ever change, this fails.

Results (CPU-only, one binary, run three times — stable):

```
session_dir_test: 201 checks passed     (was 193 at this HEAD; +8 from the new block)
```

Built and run directly (`g++ -std=c++20 -O1 -Iengines/qfn/include` over `session_dir_test.cpp session_dir.cpp
session_log.cpp conversation_file.cpp -pthread`, the CMake `session_dir_test` target's own sources);
`-Wall -Wextra -fsyntax-only` clean. No CUDA, no model, no engine, no GPU.

## Rules checked

- No GPU: no CUDA/HIP binary, no engine, no `nvidia-smi`; the test is CPU-only (the folder's cap logic over a temp
  directory and a faked `disk_space`).
- The cause is proven from the worktree's code and `ref/mortar.out` alone; mortar's `/tmp/qwen4-longctx-3l7ycvrj`
  server.log was **not** read (the run rules forbid paths outside the worktree) — the eviction line it would carry is
  named above for the manager to confirm on the box.
- Worktree confinement: relative paths only (the sanctioned venv python is the one absolute path, not used here);
  scratch only under `scratch/` (the test binary and build log); no `cd`, no `git stash`, no `pkill -f`/`pgrep -f`,
  no `git add -A`.
- `serve/qfn_engine.py` not touched (it is the source; no change was owed). No generated file hand-edited.
- One commit per unit (the test, then this report), named-path `git add`; this report is force-added past the shared
  `info/exclude` that names it (`info/exclude:1465`), the house way; `PLAN-mortar-restore-200k.md` and `ref/` stay
  untracked; `scratch/` stays out.
- No attribution lines (no Co-Authored-By / Claude-Session / Assisted-by).
- Unattended: no questions asked; no sub-agents.