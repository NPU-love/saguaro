# REPORT-port-slots-save-restore

**Plan:** `PLAN-port-slots-save-restore.md` (1.3.8, shortlist-138 §3 - "code-only", base `saguaro/q1-rel-137`;
this worktree started at `cde67168cb`, the slot-picture-saves review; the tree's `VERSION` reads 1.3.7-rc1).
**Branch:** `saguaro/q1-port-slots-save-restore`.  **Commits:** `eb2dfd09fc` (the surface), `b324484274` (the
test), `46ee442b56` (the NOTICE credit), plus this report.
**Upstream:** Strata PR #9483 (Niko1221/Strata, **open draft**, +967/-0, not merged) - read with `gh pr view/diff`
into `scratch/pr9483.diff` before auditing.

## The audit: what applies, what does not, and why

The PR has three halves; the plan's cited spot (our `/slots` list-only at `serve/server.py:10255-10265`) was
verified first and is exactly as cited.

1. **The q4lite engine half** (`engine/src/q4lite/*`: the `SAVE`/`RESTORE` + `BSAVE`/`BRESTORE` serve lines, the
   `Q4SLOT01` file format, `Q4Engine::slot_save/slot_restore`, the Mixers' `slot_flush/slot_regions/slot_restored`,
   the slotfile helpers, `INFO slot_files=1`) - **does not apply**: this tree has no strata-q4-lite.  Our Qwen4 runs
   on `engines/qfn` (saguaro-qfn, the batch protocol), which **already has its own disk sessions**: the
   `SAVE <path>` / `RESTORE <path>` lines at `engines/qfn/src/program/generate.cpp:24018-24370` (answers
   `SAVED`/`RESTORED`/`SERR <kind> <published> <reason>`, plus `SESSION`/`SWAIT` progress; the conversation_file
   format; its files open `O_NOFOLLOW`, `engines/qfn/src/core/conversation_file.cpp:353,361`).  Upstream's flat
   device-region capture has no counterpart here (this engine's state is checkpoints, KV pools, GDN and the session
   dir), so there is nothing to port file-for-file.
2. **The DFlash2 fix** (the PR's second commit: tokens accepted after the answer's end were left in the engine
   unlisted, so the next turn re-read the prompt and `SAVE` was refused) - **does not apply as code**: it edits
   Strata's `Q4Dflash2Runner::decode_greedy/decode_sampled`, which does not exist here; `engines/qfn`'s DFlash2
   (`engines/qfn/src/core/dflash2.cpp`) is a different implementation.  Whether our engine carries the same class
   of bug was **not audited** (out of this card's scope; an open question below).
3. **The server half** (`terminal/serve/server.py`) - **partially applies, and is what was ported**.  Upstream
   extends a server that already had the disk-session surface; our `serve/server.py` had **none** (`/slots` was
   list-only, no `--slot-save-path`, no POST handler).  But the driver side already existed here:
   `serve/qfn_engine.py`'s `session_file()` (`serve/qfn_engine.py:3246`) and `SessionRefused` (`:393`) implement
   exactly the `SAVED`/`RESTORED`/`SERR` protocol - **dead code, with no caller anywhere in the tree**.  The port
   adds the missing HTTP surface on top of it (the plan's "small-medium serve-side").
   - The **parallel half** (`BSAVE`/`BRESTORE`, `/slots/N`, `/slots/auto` into a named slot, `last_slot` tracking)
     **does not apply**: `engines/qfn` refuses session files with `--batch`
     (`engines/qfn/src/program/generate.cpp:24061`, "session files do not support --batch (parallel requests)"),
     and adding `BSAVE`/`BRESTORE` to the QFN engine is a large C++ engine project on a different state model -
     not the serve-side scope this plan names.  The ported surface answers **501** for a batch engine, the same
     answer upstream gives an engine without `slot_files=1` (never sending it a line).

The plan's "if it does not apply, say so and stop" does not end the run: the cited spot applied, and the server
half ports - only the engine halves do not, and those are named above and in the report rather than ported.

## What changed

**`serve/server.py`** (commit `eb2dfd09fc`, +101):

1. The docstring's endpoint list gains the `--slot-save-path` paragraph (`:10`).
2. `SLOT_FILE_WAIT_S = 30.0` (`:296`) - how long a save/restore waits for a request in flight before its 503
   (upstream's `CONTROL_WAIT_S` shape).
3. `slot_filename_problem()` (`:969`) - the `{"filename": NAME}` must be a plain name inside the save folder: no
   path, no `/` or `\`, no `..`, no control characters, at most 255 bytes; refused with a 400 before the engine
   sees anything.
4. `Service.slot_save_path` (`:4158`), default `None`: without it the surface is off (501) - **the default-off
   switch the plan asks for; nothing is ever written unless the operator opts in** (upstream: "Slot files stay
   opt-in").
5. The `do_POST` route (`:10352`): `POST /slots/<id>` -> `_slot_file`.
6. `Handler._slot_file()` (`:10545`) - the gating order is upstream's: 501 "slot save/restore is disabled (start
   the server with --slot-save-path DIR)" without the folder or without an engine `session_file` (the line driver,
   the mock); 501 "not available with parallel requests" when `engine.batch` (the QFN engine refuses them with
   `--batch`; see the audit); 400 for a slot other than `0`/`auto`, an unknown action, a bad filename; 404 for a
   missing file on restore; then the FIFO is taken (a request in flight finishes first; `SLOT_FILE_WAIT_S` then
   503), `engine.session_file(action, path)` runs between the two requests, and the place is given back before
   the answer.  The engine's `SERR` maps through `SessionRefused` (invalid 400, storage 507, memory 503, io 500;
   `error.published: true` when the new file replaced the old one before a later step failed), an ended engine is
   a 503 "the next request restarts it", and the success bodies are llama-server's shape (`id_slot`, `filename`,
   `n_saved`/`n_written`, `n_restored`/`n_read`, `timings.save_ms`/`restore_ms`).
7. `--slot-save-path DIR` (`:12560`) and the `main()` wiring (`:12775`, also `"slot_save_path"` in the config,
   one start-up line when on).

`serve/qfn_engine.py` is **untouched** (its `session_file` already did everything; the run brief's
"never edit it by hand / extract_qfn_engine.py" rule is moot - no change was needed, and neither
`engines/qfn/serve/server.py` nor `tools/saguaro/extract_qfn_engine.py` exists in this tree; the file's own
header says it is the source).

**`serve/test_slot_files.py`** (commit `b324484274`, new, 13 tests) - upstream's
`test_qwen4_slot_files.py` adapted to this server (a `MockEngine` plus a `session_file` stand-in that records the
lines; the save folder under `scratch/`, the repo's own temp place).  It pins: the round trip's `SAVE`/`RESTORE`
lines and bodies, `auto` = slot 0, the three 501s (off, no session files, parallel - **no line ever sent**), the
400s (slot, action, filename incl. paths, `..`, control chars, oversize), the 404, the `SERR` kinds' codes with
`published`, the dead engine's 503, the busy engine waited for then 503 (and 200 once free), and a malformed body.

**`NOTICE.md`** (commit `46ee442b56`): the credit for the ported API shape - Strata PR #9483, MIT License,
Copyright (c) 2026 Strata contributors - and the naming of the engine half as not ported.

No behaviour changes without the opt-in: with no `--slot-save-path` the only difference is that `POST /slots/<id>`
answers the documented 501 instead of falling through to 404; every other endpoint is untouched (247 + 69 existing
tests green, below).

## Tests run and their results (off-card, CPU only, one module at a time)

| What | Result |
|---|---|
| `serve.test_slot_files` (new) | **13 tests, OK** (`python -m unittest serve.test_slot_files -v`) |
| `serve.test_server` (the touched module's own) | **247 tests, OK, rc 0** (70.8 s) |
| `serve.test_models` (the server harness) | **69 tests, OK, rc 0** (4.9 s) |
| `tools/check_non_linux.py` (the plan names it) | **rc 0**: 30 of 31 sources checked, the Linux and non-Linux worlds agree; 1 named skip (`src/core/mtp.cpp` includes `ggml.h`, no llama.cpp checkout in `third_party/`) |
| `nvcc`/`hipcc -fsyntax-only` | **n/a**: no C/CUDA/HIP file changed (the port is serve-side Python only); no engine build owed |
| smoke (`scratch/smoke_slots.py`, pre-test scaffold) | 13 checks OK - superseded by the test module |

No GPU was touched: no engine, no CUDA/HIP binary, no `nvidia-smi`.  No sub-agents; relative paths only; temp
files under `scratch/` (gitignored).

## The manager's card test (<= 5 min, on-card)

The HTTP wiring and the driver's `session_file` are pinned off-card; the **real engine's** `SAVE`/`RESTORE`
(`generate.cpp:24018+`) through this surface has never run end-to-end (the driver method had no caller until
now).  With a Qwen4/QFN config **without** `--parallel`:

1. Start: `python -m serve.server --config <qwen4 config> --slot-save-path scratch/slots`
   (the start must print `slot save/restore: on`).
2. One chat: `POST /v1/chat/completions` with a short prompt -> 200.
3. Save: `curl -X POST "http://127.0.0.1:8095/slots/0?action=save" -H "Content-Type: application/json" -d '{"filename":"s.bin"}'`
   -> 200 with `"n_saved"` = the conversation's tokens; `scratch/slots/s.bin` exists and is non-empty.
4. Evict, then restore: a second chat with another prompt, then the same curl with `action=restore` -> 200 with
   `"n_restored"`; re-send the first conversation -> it continues (the engine's log shows a small "read" figure,
   the resume).
5. Negative: with a `--parallel` config the same save -> 501 "not available with parallel requests", and no file
   appears.

Optionally on the card box: `python -m unittest serve.test_slot_files` (CPU only, ~4 s).

**GPU tests left to the manager** (listed, not run here): the card test above; nothing else - upstream's
`q4_slot_files_client.py` is not applicable (no q4lite engine in this tree).

## Open questions

1. **Parallel slot save/restore** - the PR's headline (`/slots/N`, `/slots/auto`, `BSAVE`/`BRESTORE`) needs the
   QFN engine to write an idle batch slot's conversation (its state model differs from q4lite's flat regions);
   that is a separate engine card.  Until then the surface answers 501 for `--parallel`.
2. **The DFlash2 unlisted-tokens class of bug in `engines/qfn`**: upstream fixed it in their runner because it
   broke `SAVE` (the engine held tokens the server's list did not).  Our engine's SAVE has its own prechecks
   (`generate.cpp:24081` "no complete session to save", the position/count checks); whether our DFlash2 path can
   end an answer inside an accepted window and leave tokens unlisted was not audited here.
3. **The save folder is not validated at start**: a missing/unwritable `--slot-save-path` DIR surfaces as the
   engine's `SERR storage` (507) on the first save, as upstream's disk-full 507 does.  An early mkdir/check can
   be added if wanted.
4. **Symlinks**: the server's restore existence check follows links, but the engine opens `O_NOFOLLOW`
   (`conversation_file.cpp:353,361`), so a symlinked file is refused engine-side (`SERR invalid` -> 400).  Left
   to the engine, matching upstream's engine-side `O_NOFOLLOW`.
5. **The PR is an open draft** with no scope agreement ("I am glad to split or change this"); if it lands with a
   different shape (their `slot_files=1` INFO word, their `/slots/auto` semantics for batch), this surface may
   need a reconciliation pass.

*Report written unattended; no questions asked; the plan's steps are all committed above.*