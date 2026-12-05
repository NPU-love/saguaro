# REPORT-p1-restore-off-serve-thread

Plan p1-restore-off-serve-thread (FEATURES.md work-queue item 3 / the a4 checklist audit's S3.1,
base `e2ff07527`, branch `saguaro/q1-p1-restore-off-serve-thread`). Four commits, one per engine:
`d3b20afe3` (ds4), `2918230f6` (mm3), `eb19195ea` (glm), `3b077d5f6` (ik2). No GPU anything here;
CPU only, one test module at a time, the engine builds compile-checked. The card runs are the
manager's (listed below).

## The problem

GLM, DeepSeek (DS4), Inkling-2 (IK2) and MiniMax (MM3) each loaded a restored conversation
synchronously on the serve thread while every other conversation waited:

- DS4 — `src/ds4/ds4_main.cpp` `slot_take`: the slot's file read inline, then `Model::slot_load`.
- MM3 — `src/mm3/mm3_main.cpp` `SlotStore::load`: `fopen` + `Model::state_load` inline.
- GLM — `src/program/generate.cpp` `slot_take`: `Glm5Model::slot_load(path)` inline.
- IK2 — `src/ik2/ik2_main.cu` `unpark` -> `conv_read`: the file read + parse inline.

A 100K-context conversation's state is GB-scale, so the read is its seconds - Qwen4's 8-36 s
stalls were the cited case, and these engines have the same shape. For fleets whose conversations
are displaced and restored constantly this is the biggest throughput cliff after the read queue.

QFN does not do this. Its restore runs on a thread of its own while the batch loop goes on
(`engines/qfn/src/program/generate.cpp:19123-19172` - the admission's setup thread, "a restore
waits for the devices, which may be reading another admission's piece"), its session preloader
reads the saved conversations' files into RAM ahead of the restore
(`engines/qfn/src/core/session_dir.cpp:531-563`, `preload_loop`), and q36 - the Qwen4 path on this
engine family - reads a saved conversation back from disk "on a thread of its own while the decode
windows of the slots go on: only the request that wants it waits. The bytes land in host RAM; the
caller loads them into the session - the same bytes the read on this thread gave, the same state"
(`engines/qfn/src/qwen35/q36_engine.cu`'s `fetch_beside`). The same shape already landed in this
repo twice: qwen4-metal's worker read-back (`5b1b0d9ad`) and, on the save side, MM3's S7 park
worker (`6f6026c78`) - this plan is the restore half of that mirror.

## The change

One host-only restore worker per engine, ported from QFN's design, wired so the disk read leaves
the serve thread and only the request that wants the conversation waits for it. The worker is the
same in all four (`src/<engine>/<engine>_restore.hpp`, namespace per engine): a `Pool` posts a
file's read and returns at once, its one thread lands the bytes in host RAM, and the serve thread
`reap()`s them or `wait()`s for one named read. The worker's read is handed in as a function (as
MM3's park worker hands in its copies), so the pool's rules are testable without a GPU.

The state's copy into the model stays on the serve thread in all four - `slot_load` / `state_load`
/ `conv_read`+`full_rows` write the bound conversation's rows and must not run beside another
conversation's decode - and the bytes it gets are the same bytes the read gave, so the state is the
same state. That is the whole of QFN's `fetch_beside` rule: move the upload, keep the load.

Per engine:

- **DS4** (`d3b20afe3`) - `--parallel`: a GEN whose best kept conversation is a file slot whose
  read has not landed (`restore_wait`, speculative - `slot_best` at no floor) has that read posted
  and the request waits, its line at the head of `waiting`, while the loop goes on with the others.
  The worker's thread posts a line event on the rig (`restore_land` - the rig's `add` is
  thread-safe, as the reader's lines are); it puts the bytes by the slot (`fetched`) and admits the
  request again, `slot_take` then taking them from RAM. One conversation: `slot_take` posts and
  waits for its own. A picture's request (GENI) is not deferred (slot_best's picture check needs
  the prompt's pictures) and reads inline as before. DS4's `slot_load` has a native RAM overload,
  so no memory stream is needed - the worker is portable (no Windows fallback required).
- **MM3** (`2918230f6`) - `--parallel`: a request whose best kept conversation is a file slot whose
  read has not landed (`SlotStore::pick`, the same pick `load` makes) has that read posted and
  waits in a `deferred` list out of `waiting` - so the scan never re-parses its prompt while the
  read is in flight and the decode beside it keeps its speed. The loop reaps the landed reads
  (`reap_restores`) and moves the finished requests back to `waiting`; `load` takes the bytes from
  RAM. `state_load` takes a `FILE*`, so the bytes go through `fmemopen` (Windows' CRT has none: the
  file is read on the serve thread there, as before, and nothing is deferred). One conversation:
  `load` posts and waits for its own. The loop waits for the next landing (`wait_any(25)`) rather
  than spin when every request it holds waits for its own read - the 25 ms re-polls the input, so
  a STOP or QUIT is never held past it by a read.
- **GLM** (`eb19195ea`) - `--parallel` / `SAGUARO_GLM_SEQS` (`gen_admit`): a request whose best
  kept conversation is a file slot whose read has not landed (`restore_defer_bin` - `slot_take`'s
  own pick, pictures and all) has that read posted and waits in `pending`, out of the serve
  thread's way, so the conversations decoding beside it keep running. The loop reaps
  (`reap_restores`) and `admit_pending` admits the request again - `slot_take` takes the bytes from
  `fetched` through `slot_load`'s RAM overload. A request deferred whose read is still in flight is
  skipped by `admit_pending` (no re-parse each pass), and the loop waits for the next landing
  rather than block on the next line when nothing runs. `Glm5Model::slot_load` has a native RAM
  overload, so the worker is portable.
- **IK2** (`3b077d5f6`) - `unpark`'s `conv_read` of a parked conversation's file becomes
  `conv_read_async`: the read posted to the worker, waited for here (the request waits for its own),
  the bytes parsed through `conv_read`'s new memory-stream path (`fmemopen`; the parse and the rows
  into the K / V stay on the serve thread), then reaped - a long run holds no conversation it read
  back. This is the path the audit names: IK2's `--parallel` scheduler (`g_par > 1`) keeps its
  conversations resident in RAM (`sh` + `snaps`) and reads none back from disk, so the disk restore
  is the one-conversation serve path's, where the read is posted and waited for on the spot. Windows
  reads the file on the serve thread as before.

No legacy switches (the plan's rule): the worker is always on where a disk restore happens. The
q36 / qwen4-metal precedents carried a `SAGUARO_*_RESTORE_BESIDE=0` switch back to the inline read;
there is no such switch here (see Open questions).

A bug the CPU tests caught and fixed before any commit: the `Pool::post` first queued the job
without waking the worker's condition variable, so a post that arrived while the worker was already
waiting was never seen and `flush()` deadlocked - deterministic in `test_reap_order_and_flush`. The
queue and the wake now go together (`post` notifies under the lock, as MM3's `ParkQueue::post`
does). Every engine's header carries the fix.

## Files changed

Per engine, one commit each - a new host-only worker header, the engine's serve wiring, a CPU-only
test, and the test's CMake target:

- DS4 `d3b20afe3`: `src/ds4/ds4_restore.hpp` (new), `src/ds4/ds4_main.cpp`,
  `tests/ds4_restore_test.cpp` (new), `CMakeLists.txt`.
- MM3 `2918230f6`: `src/mm3/mm3_restore.hpp` (new), `src/mm3/mm3_main.cpp`,
  `tests/mm3_restore_test.cpp` (new), `CMakeLists.txt`.
- GLM `eb19195ea`: `src/program/glm_restore.hpp` (new), `src/program/generate.cpp`,
  `tests/glm_restore_test.cpp` (new), `CMakeLists.txt`.
- IK2 `3b077d5f6`: `src/ik2/ik2_restore.hpp` (new), `src/ik2/ik2_main.cu`,
  `tests/ik2_restore_test.cpp` (new), `CMakeLists.txt`.

## Tests run (results)

The plan names each engine's own restore test; the four were run one at a time, CPU-only, compiled
both directly on the CI g++ line (`-std=c++20 -O2 -Wall -Wextra -Werror -pthread`) and through the
CMake target added beside each engine's other host-only tests:

- `ds4_restore_test` - ok; green over 10 repeat runs. The full CUDA build of `maya-ds4` links
  (`saguaro-ds4`, build exit 0) and the built test passes.
- `mm3_restore_test` - ok; green over 5 repeat runs. The full CUDA build of `maya-mm3` links
  (`saguaro-mm3`, build exit 0) and the built test passes.
- `glm_restore_test` - ok; green over 3 repeat runs. `generate.cpp` compiles and the `maya` (GLM)
  engine links with the change (`saguaro-glm`, build exit 0). The engine's link needs the CUDA
  driver for `libmaya_mmq.a`'s `cuGetErrorString` - a pre-existing gap in this box's `maya`-target
  link line (`maya-ds4` avoids it by linking `maya_mmq` on HIP only); the link was verified by
  adding the driver stub with `--no-as-needed` temporarily and reverting it (environment-specific,
  not part of the port). The manager's build links every NVIDIA target (CONTRIBUTING).
- `ik2_restore_test` - ok; green over 3 repeat runs. `ik2_main.cu` compiles clean under the
  build's own nvcc line (exit 0, 0 errors, no new warning in the changed regions); the engine's
  link adds no symbol (the worker is header-only).

Each test pins the pool's rules without a GPU or a model: the read runs on the worker's thread and
not the caller's (a gated reader pins the thread, not a timing), `wait` names one read and not the
queue behind it, `find`/`in_flight`/`reap`/`flush`/`wait_any`, a failure propagates with its words,
the notify fires on the worker's thread, and the destructor drains then joins. No engine GPU test
was run (the cards serve other work); none is owed by these diffs beyond the card list below.

## Left for the manager (needs a GPU)

The card runs, batched (none done here - no GPU was touched):

1. **DS4** - a displaced 100K conversation restored beside four decoding chats (`--parallel`): the
   log's "read a saved conversation's file (... off the serve thread)" line, the other chats' tok/s
   unchanged across the restore, the restored request's `DONE ... reused` unchanged, and a GENI
   (picture) request still reading inline.
2. **MM3** - the same beside `--parallel`, plus: a STOP and a QUIT during a deferred read are taken
   within the 25 ms poll (not held past it by the read), and the Windows/inline path is not taken
   on Linux.
3. **GLM** - the same beside `--parallel` / `SAGUARO_GLM_SEQS`, plus: a request whose snapshot or
   checkpoint covers more than the slot is not needlessly deferred (the speculative pick), the
   none-running wait (`wait_any`) does not spin or miss a line, and with `SAGUARO_GLM_SLOT_FAST=1`:
   displace a conversation and immediately continue it (the restore racing the slot's background
   save - the window is the whole write) - the worker's reader waits for that write first, as the
   baseline's `slot_load(path)` did, and the conversation comes back instead of the slot being
   dropped with it.
4. **IK2** - a displaced conversation restored on the one-conversation path: the read-back line, the
   `DONE ... reused` unchanged. (The `--parallel` path keeps conversations resident and reads none
   back, so there is no card run owed there for the restore.)
5. Each engine's parity: the restored conversation's answer bit-for-bit what the inline read gave
   (the bytes are the same bytes, so this should hold - it is the acceptance proof).

## Open questions

- **No off switch.** The plan says no legacy switches, so the worker is always on where a disk
  restore happens. The q36 / qwen4-metal precedents carried a `SAGUARO_*_RESTORE_BESIDE=0` to fall
  back to the inline read; if a card run shows a regression there is no switch to fall back to -
  the fallback would be a revert of the engine's commit. Worth deciding whether a switch is wanted
  after the card runs.
- **The deferrals are speculative.** DS4 (`slot_best` at no floor), MM3 (`pick`) and GLM
  (`restore_defer_bin`) post the read for the slot the request will most likely continue; the pick
  at load time can differ (DS4's floor comes from the model's state, GLM's request may land on a
  context whose snapshot covers more). A mismatch wastes one read (the bytes wait in `fetched` for
  the request that does, or the slot reads inline as before) - harmless, but the wasted-read rate on
  a real fleet is worth watching in the log.
- **IK2's benefit is structural, not overlap.** IK2's disk restore is the one-conversation serve
  path's (the `--parallel` scheduler keeps conversations resident and reads none back), so the port
  moves the disk I/O off the serve thread with the request waiting for its own read - there is no
  second conversation decoding beside it to overlap with. Making that path overlap a read with
  other work would mean giving the one-conversation loop a waiting queue and a deferral (as DS4/MM3/
  GLM have); that is a larger change to IK2's serve loop and is left as a follow-up if the card
  runs show it matters.
- **GLM's link line.** The `maya` (GLM) target's link needs the CUDA driver for `libmaya_mmq.a`'s
  `cuGetErrorString`, which this box's link line does not supply (pre-existing; `maya-ds4` avoids
  it). The manager's build links every NVIDIA target, so this is noted rather than fixed here -
  fixing the `maya` target's driver linkage is a build-config change outside this plan.
- **MM3 / IK2 on Windows.** Both fall back to the inline file read there (Windows' CRT has no
  `fmemopen`), so the worker is Linux-only for those two; DS4 and GLM use the model's native RAM
  overload and are portable. Whether the Windows fallback matters for any deployment is an open
  question (the CUDA engines are deployed on Linux/NVIDIA).