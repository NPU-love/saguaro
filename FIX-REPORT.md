# FIX-REPORT - port-slots-save-restore (the review fixes)

**Review:** `REVIEW-RESULT.md` - verdict **FIX-FIRST**: one confirmed correctness bug (finding 1) plus four nits.
**Plan / report:** `PLAN-port-slots-save-restore.md`, `REPORT-port-slots-save-restore.md` (base `cde67168cb`).
**Commits this run:** `6b505629e6` (finding 1), `ecb453558f` (nit 3), `3ef6652e14` (nit 4), plus this report.
Each commit is one finding's fix with its test; no other file is touched (`git diff --stat`: only `serve/server.py`
and `serve/test_slot_files.py`).

## Finding 1 (must fix) - FIXED: a closed engine now answers 503, not 400

**The bug (as the review confirmed):** after an idle unload or `/models/unload` - both end the engine through
`Service.unload` (`serve/server.py:4756`), which leaves the driver's `proc = None` (`serve/qfn_engine.py:3437`) -
`POST /slots/0?action=save` reached `svc.engine.session_file(...)`, whose write (`serve/qfn_engine.py:3261`) raised
`AttributeError: 'NoneType' object has no attribute 'stdin'`; `_slot_file`'s handlers caught `SessionRefused`,
`EngineDied` and `ValueError` but not `AttributeError`, so `do_POST`'s malformed-request door answered
**400** plus a log traceback. The state is "the engine is not running", which every other path answers 503.

**The fix** (`serve/server.py:10601-10606`, commit `6b505629e6`): inside the FIFO, before the driver call,
`_slot_file` now guards on `alive()` - the `_props` pattern the review cites (`serve/server.py:10631`) - and answers
the dead engine's 503: `{"error": {"type": "server_error", "message": "the engine is not running; the next request
restarts it"}}` - the same shape as the crash path's 503 (`serve/server.py:10619`). The guard sits **inside** the
FIFO, which makes it race-free: `Service.unload` closes the engine only while it holds the FIFO
(`serve/server.py:4741` non-blocking acquire, then `close()` at `:4756`), so the engine cannot be closed between
the guard and the call. The review's alternative (catch `AttributeError`) would also have worked but turns any
`AttributeError` inside the driver into a 503; the explicit guard says what it means. The `_slot_file` docstring
gains the sentence, and the REPORT's claim that "an ended engine is a 503 'the next request restarts it'"
(REPORT lines 66-67) - which the review found over-claimed, holding only for the crash path - is now true for both.

**The test** (`serve/test_slot_files.py:171`, `test_a_closed_engine_is_503_not_400`): the **real** QFN driver,
`lazy=True` - nothing spawned, no GPU (the review's own probe shape) - with `slot_save_path` set; asserts
`alive()` is false, then that **save and restore** both answer 503 with "restarts" (restore's file exists first, so
the 404 gate is behind the guard, pinning the documented gate order). Verified three ways: the module green, and
the review's probe `scratch/review_unloaded_probe.py` - which reproduced the 400 before the fix - now answers
`503 {"error": {"type": "server_error", "message": "the engine is not running; the next request restarts it"}}`.

## Nits

### 2. Feature-OFF is not byte-identical (501 where it previously fell through to 404) - NOT FIXED, on purpose

The review itself calls this acceptable and flags it "so the choice is on the record": the deviation is disclosed
in the REPORT (lines 87-89), it matches upstream llama-server's disabled-state 501, and no client can have depended
on the 404 of a route that did not exist. Reverting to a fall-through 404 would contradict the ported surface's
documented answer (the module docstring, the `--slot-save-path` help and the REPORT all say 501) for no client
benefit. Left as the review left it: disclosed, accepted, on the record.

### 3. One 501 message for two different off-reasons - FIXED

**The change** (`serve/server.py:10569-10577`, commit `ecb453558f`): the combined
`if not svc.slot_save_path or not hasattr(svc.engine, "session_file")` is split. Without `--slot-save-path` the
message stays "slot save/restore is disabled (start the server with --slot-save-path DIR)" - the fix really is the
server's own switch. For an engine without `session_file` (the line driver, the mock) it now says "slot save/restore
is not available with this engine (only the QFN engine writes session files)" - the fix is the engine, and the
message no longer sends the operator to a flag that will not enable the surface. Both tests pin which message each
off-reason gives (`serve/test_slot_files.py:99-112`).

### 4. The filename limit counted characters - FIXED

**The change** (`serve/server.py:969-977`, commit `3ef6652e14`): `len(name) > 255` is now
`len(name.encode("utf-8", "surrogatepass")) > 255` - a file name's limit is in bytes (NAME_MAX on the usual
filesystems), so the review's case (255 CJK characters = 765 UTF-8 bytes) is refused with a clean 400 instead of
passing to fail engine-side later (`SERR` -> 507/500). The docstring now states the limit. One note on the review's
premise: no code docstring said "bytes" - the words are the REPORT's (lines 52-54: "at most 255 bytes"); the fix
makes the code, its docstring and the REPORT agree. `surrogatepass` rather than plain `.encode()`: JSON can carry a
lone surrogate (`"\ud800"`), which `.encode()` raises `UnicodeEncodeError` on - and this call sits outside the
request's `try` (`serve/server.py:10583` vs the `except ValueError` at `:10620`), where a raise would drop the
connection instead of answering 400 (today such a name at least reaches the driver and answers 400 via the
`ValueError` handler). With `surrogatepass` the length check never raises and such names behave exactly as before.
The test pins both sides (`serve/test_slot_files.py:133-146`): 258 and 765 bytes are 400; exactly 255 bytes
(`"会" * 85`) passes the check to the 404.

### 5. The restore 404 check runs before the FIFO is taken (TOCTOU) - NOT FIXED, harmless as the review says

The window (a file deleted between the `os.path.isfile` at `serve/server.py:10594` and the engine's read) ends in
the engine's `SERR`, which the handlers already map to its code with `published` (`serve/server.py:10613-10617`) -
the review: "Harmless TOCTOU". Moving the check inside the FIFO would make every missing-file 404 wait for a
request in flight (up to `SLOT_FILE_WAIT_S`) and would change the gate order the REPORT documents (501s -> 400s ->
404 -> FIFO -> engine) for a state the engine answers correctly anyway. The symlink variant stays the REPORT's open
question 4 (engine-side `O_NOFOLLOW`, `engines/qfn/src/core/conversation_file.cpp:353,361`), not a server-side fix.

## Tests run (off-card, CPU only, one module at a time - the ones the plan names)

| What | Result |
|---|---|
| `serve.test_slot_files` (the change's own module) | **14 tests, OK** (2.8 s) - the port's 13 plus `test_a_closed_engine_is_503_not_400`; re-run green after every commit |
| `serve.test_server` (the touched module's own suite) | **247 tests, OK** (66.2 s) - the review's count reproduces |
| `tools/check_non_linux.py` (the plan names it) | **rc 0**: 30 of 31 sources, 1 named skip (`mtp.cpp`/ggml.h) - output in `scratch/check_non_linux.out` |
| `nvcc`/`hipcc -fsyntax-only` | **n/a**, as in the review: the run's diff touches only `.py` (this report: `.md`) - `git diff --stat cde67168cb..HEAD` shows 4 files, none of them C++ |
| `scratch/review_unloaded_probe.py` (the review's probe, no GPU) | re-run after the fix: **503** with the new message (was 400 "malformed request (AttributeError ...)") |

`serve.test_models` not re-run: `serve/models.py` is untouched (the review's note stands). No GPU was touched by
this run: no engine, no CUDA/HIP binary, no `nvidia-smi`.

## GPU tests left to the manager (listed, not run here)

1. The REPORT's card test (<= 5 min), unchanged: end-to-end `SAVE`/`RESTORE` through the new surface on a real QFN
   engine without `--parallel` (start with `--slot-save-path`, one chat, save, second chat, restore, re-send; the
   negative `--parallel` 501).
2. The review's addition: a save after an idle unload / `/models/unload` must answer the **503**, not the 400 of
   finding 1. The refusal itself is now pinned off-card by `test_a_closed_engine_is_503_not_400` (the real lazy
   driver, no GPU); what only a card run confirms is the rest of the story the 503 promises - that the **next**
   request starts the engine again and the conversation round trip still works after the unload.

## Run notes

No sub-agents; every step done in this worktree, relative paths only (the one exception: the venv's Python);
no `cd`, no `git stash`, no `pkill -f`/`pgrep -f`; temp files and command output under `scratch/` only; nothing
outside the worktree read, listed or written; no questions asked. Commits per finding with explicit `git add` of
the files changed (never `git add -A`); no Co-Authored-By / Claude-Session / Assisted-by lines. `serve/qfn_engine.py`
untouched (the generated-file rule never engaged - no driver change was needed). `REVIEW-RESULT.md` left exactly as
the review placed it (modified, uncommitted - the manager commits the reviews; the previous one at `cde67168cb`).