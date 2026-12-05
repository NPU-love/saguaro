# FIX-REPORT-p1-restore-off-serve-thread

Fixes for `REVIEW-RESULT.md` (the review of this branch against `PLAN-p1-restore-off-serve-thread.md`).
The review's verdict was FIX-FIRST: one blocking correctness bug (GLM, `SAGUARO_GLM_SLOT_FAST=1`) and
seven nits. Every FIX-FIRST finding and every cheap nit is fixed here; each fix is its own commit. The
one nit not changed (the report's commit count, nit 8) is explained below. No GPU was touched - no
CUDA/HIP binary, no engine run, no `nvidia-smi`; the card runs stay with the manager (listed at the
end). Everything ran inside the worktree, relative paths only, temp files and logs under `scratch/`.

The seven fix commits, oldest first, on top of the report commit `583bb01fc`:

- `61fbb9785` glm: the FIX-FIRST (finding 1) + the REPORT card-run addition
- `ec9998b8c` ds4, mm3: the one-conversation loop reaps the pool (finding 2)
- `14b7548f5` ds4, mm3: a slot's landed read goes with it when the slot drops (finding 3)
- `68b43db74` ik2: the read bytes are moved into the memory stream, not copied again (finding 6)
- `11dd83cfc` mm3: the deferral comment says what the fallback does (finding 7)
- `fb7aee199` ds4: a deferred request waits in its own list (findings 4-5)
- `f0e6727fd` ds4, mm3, glm: the landed read's line prints the size it read (an additional bug, below)

## Finding 1 (FIX-FIRST, blocking): GLM - a restore racing the slot's own background save drops and cancels the slot

**Changed** - `61fbb9785`, `src/program/generate.cpp`. The restore worker's read is handed to the pool
as a function (`set_reader`, the seam the CPU test already pins). GLM now hands it a reader that calls
`Glm5Model::slot_wait(path)` before `read_file`:

```cpp
restores.set_reader([](const std::string& path, std::vector<uint8_t>& out, std::string& err) {
    maya::core::Glm5Model::slot_wait(path);
    return maya::program::restore::read_file(path, out, err);
});
```

`slot_wait` is the model's own wait for a slot's background write (`glm_fast_path.cu`'s
`slot_writer().wait(path)`) - the same wait the baseline's `slot_load(path)` made first
(`glm_fast_path.cu:10203`). With `SAGUARO_GLM_SLOT_FAST=1` the slot's file is written in the background
and renamed in place when whole, so its path does not exist until the writer renames; the ported read
(a plain `ifstream`) raced that write, failed ("cannot read"), and `slot_take` dropped the slot with
`slot_cancel` aborting the in-flight save - the saved conversation was gone and the request was answered
without it. Now the wait rides the worker's thread (as the baseline's serve thread carried it), the
request that wants the conversation waits for its own read (`slot_load_file`'s wait, or `gen_admit`'s
deferral), and the slot is not dropped under a write still running.

No write pending - the flag off, the write done, or the write cancelled by a `slot_drop` - `slot_wait`
returns at once and the read is the read, so the default path is unchanged. A slot dropped under a
waiting read: the writer removes the job when its write ends, the wait returns, the read fails, and the
reap finds the slot gone - no re-post, no hang. The call `slot_take` already made after a successful load
(`generate.cpp`'s "its .meta committed: slot_load waited too") holds again: the wait now happens in the
worker's read, before the bytes reach the RAM overload.

The review's note that the report never mentions `SAGUARO_GLM_SLOT_FAST` and the GLM card runs do not set
it is addressed in the same commit: `REPORT-p1-restore-off-serve-thread.md` item 3 now carries the race
(displace a conversation and immediately continue it with the flag on). The wait itself has no CPU test -
it is the model's `slot_wait`, engine-side - but the reader seam it rides is the one
`tests/glm_restore_test.cpp` already pins (the read runs on the worker's thread).

## Finding 2 (nit): DS4 + MM3 - the pool's Fetch entries are never reaped in one-conversation mode

**Changed** - `ec9998b8c`. The worker keeps every posted read in its live list until `reap()` takes it
out. In `--parallel` the loop reaps (DS4's `restore_land`, MM3's `reap_restores`); in the one-conversation
mode the read is posted and waited for inline and the bytes moved out, but nothing reaped it - one stale
entry (~150 B) accumulated per file restore for the engine's life.

- DS4 (`src/ds4/ds4_main.cpp`, `slot_bytes`): reaps right after its wait. That path runs in
  one-conversation mode only (`--parallel` returns false before posting), and `slot_bytes` is the only
  poster there, so the reap takes the finished fetch and nothing else.
- MM3 (`src/mm3/mm3_main.cpp`, `serve()`): reaps after the load block, for nothing else reaps for this
  loop. The bare `reap()` discards the husks rather than `reap_restores()`, which would file their empty
  bytes under `fetched` and log a 0.00 GB line (see the additional bug below).

## Finding 3 (nit): DS4 + MM3 - `fetched` is not cleared when a slot drops

**Changed** - `14b7548f5`. A landed read's bytes wait in `fetched` under the slot's file until the request
that continues them loads them; if the slot is dropped first (trimmed over the cap, superseded by a newer
park, a failed read's slot going), the entry was never consumed (slot paths are unique per save) and a
GB-scale buffer stayed pinned until engine end. GLM's `slot_drop` already erased the path's bytes; DS4's
`slot_drop` and MM3's `SlotStore::drop` do it now. DS4's `fetched` map moved up beside the slots it keys
(`slot_drop`, declared before it, now clears it); MM3's is a member, in scope where `drop` is.

## Findings 4-5 (nits): DS4 - `restore_wait` re-parses per pass, and a deferred request blocks the queue

**Changed** - `fb7aee199`, `src/ds4/ds4_main.cpp`. A `--parallel` request whose kept conversation's file is
still being read had its line pushed back to the head of `waiting`, and `admit_waiting` broke on the first
`admit` that returned false. Two costs: (4) every pass over that head during the seconds-long read re-ran
`restore_wait`'s `parse_gen` + `slot_best` - a full prompt parse per pass, wasted work; (5) the requests
behind it in `waiting` were not tried until its read landed, so the deferral blocked the queue (the report's
"the loop goes on with the others" held for decoding conversations but not for the waiting queue).

Now a deferred request's line goes into a `deferred` list (line + the file's path), out of `waiting` - as
MM3's deferred list does (`mm3_main.cpp`'s `Deferred`). `admit` sets a flag when it defers, and
`admit_waiting` goes on with the requests behind it instead of breaking (the no-room break -
DS4_ELASTIC_CONV - is unchanged). `restore_land`, when a read is done (landed in `fetched`, or failed and
its slot dropped - `in_flight` says neither), moves the line back to `waiting` and admits it; `slot_take`
then takes the bytes from RAM as before. `restore_wait` returns the path it waits for (empty: no deferral).
`settle`'s idle check counts the deferred list too (a deferred request keeps the engine busy as before, when
the line sat in `waiting`).

The review notes this engine wiring has no CPU test - the pool's rules are unchanged and
`ds4_restore_test` still passes, but the defer -> land -> re-admit path is covered by the manager's card
runs (REPORT items 1 and the deferral checks), not by a host test.

## Finding 6 (nit): IK2 - the worker's bytes are copied again for the memory stream

**Changed** - `68b43db74`, `src/ik2/ik2_main.cu`. `conv_read` took the restore worker's bytes as a const
pointer and copied them into its own buffer for `fmemopen` (`image = *bytes`) - a second full copy of a
GB-scale conversation per unpark. The buffer must outlive the `FILE*`, but it could be moved in: `conv_read`
is a local lambda, its only non-null-bytes caller is `conv_read_async` (the parse is the bytes' only further
use, and the fetch is reaped right after the parse), and the two other callers pass null. The parameter is
now a plain pointer and the bytes are moved. On an `fmemopen` failure the bytes are lost either way (the read
is treated as failed and the parked conversation erased, as before) - the move changes no behaviour, only the
copy.

## Finding 7 (nit): MM3 - a comment overstates the fallback

**Changed** - `11dd83cfc`, `src/mm3/mm3_main.cpp`. The speculative-pick comment said a mismatch means
"load()'s own slot reads inline as before". It does not: `load_state` posts the slot's read and waits for it
- the read stays off the serve thread, but the request waits for its own, and the loop with it, for the read's
duration (the baseline's inline read had it wait just as long, so this is no regression - the comment was).
Rewritten to say that. The same phrasing in DS4's comment is accurate there and stays: DS4's `--parallel`
`slot_take` does read a mismatched slot's file inline (`slot_bytes` returns false without a landed read).

## Finding 8 (nit): the report's commit count - not changed, and why

The review notes `REPORT-p1-restore-off-serve-thread.md`:4 says "Four commits" where the reviewed range
holds five (four engine commits + the report commit). The report's sentence - "Four commits, one per engine:
`d3b20afe3` (ds4), `2918230f6` (mm3), `eb19195ea` (glm), `3b077d5f6` (ik2)" - enumerates the four engine
commits by hash, which is what "one per engine" counts; the fifth commit in the range is the report commit
itself, which cannot carry its own hash. The sentence is accurate for what it describes, so the historical
report is left as written rather than edited to chase a self-referential count. This FIX-REPORT and its
commits are the follow-up the review's count was pointing at.

## Additional bug found while fixing the nits (not a review finding): the landed read's line prints 0.00 GB

**Changed** - `f0e6727fd`, `src/ds4/ds4_main.cpp`, `src/mm3/mm3_main.cpp`, `src/program/generate.cpp`.
Recorded here because it is real, cheap, safe, and in the exact functions the review's nits touch - but it is
not one of the review's findings, so it is called out separately and is a trivial revert if the manager
disagrees.

The "read a saved conversation's file (%.2f GB in %.1f s; off the serve thread)" line read
`f->bytes.size()` after `fetched[f->path] = std::move(f->bytes)` had moved the bytes out - a moved-from
vector is empty, so the line printed 0.00 GB for every read, however large. The size is captured before the
move now, in DS4's `restore_land`, MM3's `reap_restores` and GLM's `reap_restores`. This is the very line the
review's card runs check (REPORT items 1-3: "the log's 'read a saved conversation's file (... off the serve
thread)' line"), and a line that always prints 0.00 GB cannot serve that check. Nothing else changes; each
engine's translation unit compiles clean on the build's own line.

## Tests run (CPU-only, one at a time)

The plan names each engine's own restore test; the four were rebuilt fresh this session and run one at a
time, all ok (each creates its temp dir under the cwd and removes it; no GPU):

- `ds4_restore_test` - ok (compiled directly on the CI g++ line `-std=c++20 -O2 -Wall -Wextra -Werror -pthread`).
- `mm3_restore_test` - ok (rebuilt fresh).
- `glm_restore_test` - ok (rebuilt fresh).
- `ik2_restore_test` - ok (rebuilt fresh).

These pin the pool's rules (the read runs on the worker's thread, `wait` names one read, `find`/`in_flight`/
`reap`/`flush`/`wait_any`, a failure propagates with its words, the notify fires on the worker's thread, the
destructor drains then joins). They do NOT cover the engine wiring (defer -> land -> re-admit, the drop-on-
failure path, `fetched` consumption, the DS4 deferred list, the GLM reader's wait) - that coverage is the
manager's card runs only.

## Builds (compile-checked, no GPU run)

Each changed translation unit recompiled clean on the build's own line (`scratch/build-ds4`, the box's
configured CUDA build - compiled, not run):

- `src/program/generate.cpp` (GLM `maya`): compiles, only the pre-existing `-Wmissing-field-initializers`
  warnings on `Pending::restore_bin` (introduced by the port commit `eb19195ea`, not by these fixes).
- `src/ds4/ds4_main.cpp` (`maya-ds4`): compiles clean, no new warning.
- `src/mm3/mm3_main.cpp` (`maya-mm3`): compiles clean, no new warning.
- `src/ik2/ik2_main.cu` (`saguaro-ik2`, nvcc): compiles, exit 0, only the pre-existing #177-D warnings
  outside the changed regions.

The engine links themselves are not re-run here (the GLM `maya` link needs the CUDA driver for
`libmaya_mmq.a`'s `cuGetErrorString` - a pre-existing gap in this box's link line, noted in the report's
Open questions; the manager's build links every NVIDIA target). No engine binary was executed.

## GPU runs left to the manager (unchanged from the report, plus the FIX-FIRST addition)

The report's list (REPORT items 1-5) stands as written, and item 3 (GLM) now carries the `SAGUARO_GLM_SLOT_FAST=1`
race the FIX-FIRST lives in. None done here - no GPU was touched:

1. **DS4** - a displaced 100K conversation restored beside four decoding chats (`--parallel`): the log's
   "read a saved conversation's file (... off the serve thread)" line (now with the real size, not 0.00 GB),
   the other chats' tok/s unchanged across the restore, the restored request's `DONE ... reused` unchanged,
   a GENI (picture) request still reading inline, and - new from the deferred list (findings 4-5) - a second
   request behind a deferred one admitted while the deferred read is in flight.
2. **MM3** - the same beside `--parallel`, plus: a STOP and a QUIT during a deferred read are taken within
   the 25 ms poll (not held past it by the read), and the Windows/inline path is not taken on Linux.
3. **GLM** - the same beside `--parallel` / `SAGUARO_GLM_SEQS`, plus: a request whose snapshot or checkpoint
   covers more than the slot is not needlessly deferred (the speculative pick), the none-running wait
   (`wait_any`) does not spin or miss a line, and **with `SAGUARO_GLM_SLOT_FAST=1`: displace a conversation
   and immediately continue it** (the restore racing the slot's background save - the window is the whole
   write) - the worker's reader waits for that write first, as the baseline's `slot_load(path)` did, and the
   conversation comes back instead of the slot being dropped with it. **This is the FIX-FIRST (finding 1); it
   is the one card run that must not be skipped.**
4. **IK2** - a displaced conversation restored on the one-conversation path: the read-back line, the
   `DONE ... reused` unchanged. (The `--parallel` path keeps conversations resident and reads none back, so
   there is no card run owed there for the restore.)
5. Each engine's parity: the restored conversation's answer bit-for-bit what the inline read gave (the bytes
   are the same bytes, so this should hold - it is the acceptance proof). For GLM, run the parity with
   `SAGUARO_GLM_SLOT_FAST=1` as well, so the racing-save path is covered by the parity check too.