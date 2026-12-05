# FIX-REPORT-p1-restore-off-serve-thread

Response to the current `REVIEW-RESULT.md` (this branch's review against
`PLAN-p1-restore-off-serve-thread.md`). The review's verdict was FIX-FIRST: one blocking finding
(GLM's file-slot restore lost the model's default-on `ANY_SPLIT` support), one LOW (a DS4 shutdown
use-after-free window), and three nits. Every finding is fixed here - the FIX-FIRST, the LOW (a real
UAF, cheap to close), and all three nits; each fix is its own commit. No GPU was touched - no
CUDA/HIP binary run, no engine run, no `nvidia-smi`; the card runs stay with the manager (listed at
the end). Everything ran inside the worktree, relative paths only, temp files and logs under
`scratch/`.

The five fix commits, oldest first, on top of the previous round's report `f803b8d08`:

- `ae1c06023` glm: a file slot of another layer split falls back to the file overload's ANY_SPLIT path (finding 1, FIX-FIRST)
- `b27352774` ds4: the worker's notify runs before the job clears `busy_`, so `flush()` covers it (finding 2, LOW)
- `b5a0f5502` ik2: the pool header's comment names IK2's own path and test, not GLM's copy-paste (finding 3, nit)
- `69022ab2b` mm3: `reap_restores` skips a husk fetch - no empty `fetched` entry, no 0.00 GB line (finding 4, nit)
- `6116b79ac` glm: the three non-deferring `pending.push_back` sites name the empty `restore_bin` (finding 5, nit)

The previous round's seven fixes (`61fbb9785`..`f0e6727fd`, documented in git history at `f803b8d08`)
are verified sound by this review ("the seven FIX-REPORT commits and the additional-bug commit do what
their reports say") and are not re-litigated here.

## Finding 1 (FIX-FIRST, blocking): GLM - the file-slot restore loses ANY_SPLIT; a conversation saved under a different layer split is dropped instead of restored

**Changed** - `ae1c06023`, `src/program/generate.cpp` (plus the `slot_load_file` / `slot_take`
comments and `src/program/glm_restore.hpp`'s header comment).

The port sent the file-slot branch of `slot_take` to `slot_load_file`, which handed the worker's bytes
to `model.slot_load(f->bytes, ...)` / `model.slot_load(bytes, ...)` - the model's **RAM overload**
(`Glm5Model::slot_load(const std::vector<uint8_t>&, ...)`, `glm_fast_path.cu:10539`). That overload is
exact-split only: it requires `nh == halves.size()` (`:10556`) and an exact per-half
`hdr[0] == m->l0_ && hdr[1] == m->l1_` (`:10578`) - no `any_split`, no `owner()` remap. The baseline
sent file slots to the **file overload** (`Glm5Model::slot_load(const std::string&, ...)`,
`glm_fast_path.cu:10202`; base `generate.cpp:1737`), which accepts `nh` in `[1,64]` and, with
`SAGUARO_GLM_SLOT_ANY_SPLIT` on by default (`:10324-10326`), iterates the `nh` headers and remaps each
layer to the part that runs it now via `owner(il)` - so a start that splits the layers differently
still takes back the conversations kept before it. A slot file written by a run whose layer split
differs from the current one therefore loaded through the file overload (baseline) but was **rejected**
by the RAM overload (port); `slot_take`'s failure path then did `slot_drop(best)`, deleting the saved
conversation from disk - silent conversation loss in a default-on path, and the report's "the same
bytes the read gave, the same state" claim did not hold across the two overloads.

The fix is the review's option (a), the smallest: `slot_load_file` now falls back to the file overload
on the original path when the RAM overload fails, in both of its branches (the landed bytes in
`fetched`, and the read posted and waited for here):

```cpp
if (model.slot_load(f->bytes, len, e)) return true;
return model.slot_load(path, len, e);   // (exact-split only: the file's ANY_SPLIT path, as the baseline)
```

The file overload re-reads the file on the serve thread, but only for the rare cross-split slot, and it
reproduces the baseline exactly: it makes its own `slot_writer().wait(path)` first
(`glm_fast_path.cu:10203`), so the `SAGUARO_GLM_SLOT_FAST` racing-save protection the previous round's
FIX-FIRST added is preserved on this path too, and `ANY_SPLIT`'s `owner()` remap takes the conversation
back instead of the slot being dropped.

Why not option (b) (teach the RAM overload the file overload's `any_split`/`owner()` remap): that is the
cleaner fix, but it is a `glm_fast_path.cu` (model-layer) change outside this plan's serve-wiring scope.
Option (a) is smallest and reproduces the baseline. The trade-off option (a) accepts is noted here: for
a cross-split slot the worker's off-thread read is wasted (the RAM overload rejects its bytes, and the
file overload re-reads from disk), so such a slot is read twice - but cross-split restore is the rare
case (the split only changes between a save and a later restore), and the review's option (a) accepted
exactly this. If the card runs show cross-split restore is common, option (b) is the follow-up.

The comments that claimed the equivalence are corrected so the claim now holds: `slot_load_file`'s doc
says the RAM overload is exact-split only and a failed RAM load falls back to the file overload's
ANY_SPLIT path; `slot_take`'s comment names the fallback; `glm_restore.hpp`'s header says a slot of
another layer split falls back to the file overload.

This regression lives entirely in cross-run / cross-split restore, which none of the specified card runs
exercise (the report's items 1-5 displace and continue within a run, where the split is fixed and the
RAM overload's exact check passes). A new card run (item 6 below) restores a slot saved under a
different split - the run that would have caught this finding; it must not be skipped.

## Finding 2 (LOW): DS4 - a pending worker notify can fire after the rig it posts to is destroyed (shutdown UAF window)

**Changed** - `b27352774`, `src/ds4/ds4_restore.hpp`.

`Pool::run` set `busy_ = false` and notified **before** calling the copied `note` (`if (note) note();`),
and `Pool::flush` waits only on `q_.empty() && !busy_` - so `flush()` could return while a `note()` was
still pending. At the engine's end (`ds4_main.cpp:3655-3670`): `eng.run()` returns,
`restores.set_notify(nullptr)` clears the pool's member but **not** the `note` a worker already copied
when it popped the job, `restores.flush()` returns on `busy_ == false`, then the slot-put loop runs and
the parallel block ends, destroying `eng`. The pool `restores` is in `serve()`'s scope and outlives the
block, so its destructor joins the worker only after `eng` is gone. If the worker was descheduled
between `busy_ = false` and `note()` for the duration of that tail, `note()`
(`eng.add([&]{ restore_land(); }, kLine)`) ran against a destroyed `eng` - a use-after-free.

The fix is the review's first option, the smallest: the worker now calls `note()` **before** clearing
`busy_` (still outside the lock), so `flush()` - which waits on `!busy_` - cannot return while a note is
still pending:

```cpp
f->done.store(true, std::memory_order_release);
if (note) note();                       // (before busy_ clears: flush() then covers a pending note)
{
    std::lock_guard<std::mutex> lk(mu_);
    busy_ = false;
}
cv_.notify_all();
```

`note()` still runs outside the pool's mutex (the reader and the notify are both invoked outside it, so
there is no nested acquire of a non-reentrant lock), and `eng.add` is non-blocking (it takes the rig's
mutex briefly, checks `stopped_`, pushes, returns), so there is no deadlock: the worker calls `note()`
without holding `mu_`, and `note()` never calls back into the pool. In the common case `note()` runs
while `eng` is still alive, where `eng.add` sees `stopped_` and returns 0 (`ds4_evt.hpp:109`) - a safe
no-op; the fix closes the narrow shutdown window where the worker was descheduled past the rig's
destruction. Chosen over "give `Pool` a notify-drained flag `flush()` also waits on" and "join the
pool's thread before the rig goes away" as the smallest change that keeps the pool's existing
`flush()` / destructor contract.

Only DS4 sets a notify - MM3, GLM and IK2 reap on their own loop and never post from the worker
(`set_notify` is called only at `ds4_main.cpp:3621`), so their `note` is always null and
`if (note) note();` never fires; only `ds4_restore.hpp` needs this, and the other three pools are
untouched. Verified: `ds4_restore_test` passes (its "the notify fires on the worker's thread" and "the
destructor drains then joins" cases both exercise this path). This is shutdown-only and narrow; no new
card run is owed, though the existing DS4 card run (item 1) ends with a QUIT and so exercises the
shutdown flush.

## Finding 3 (nit): `src/ik2/ik2_restore.hpp` header comment is copy-pasted from the GLM one

**Changed** - `b5a0f5502`, `src/ik2/ik2_restore.hpp`. The comment described IK2's path with GLM's names.
It now names IK2's own: the inline read is "src/ik2/ik2_main.cu's `unpark` -> `conv_read`" (not
"src/program/generate.cpp's `slot_take` -> `Glm5Model::slot_load(path)`"), the test is
"`tests/ik2_restore_test.cpp`" (not "`tests/glm_restore_test.cpp`"), and `read_file`'s doc is "the read
`unpark`'s `conv_read` did inline (its `fopen`, now the worker's)" (not "the read `slot_take`'s
`Glm5Model::slot_load(path)` did inline"). The body is correct and unchanged; only the doc comment was
wrong. `glm_restore.hpp` and `ds4_restore.hpp`'s comments are accurate for their engines and are
untouched.

## Finding 4 (nit): MM3 - the serve_multi speculative-mismatch path can leave a husk fetch filed as an empty `fetched` entry and logged as "0.00 GB"

**Changed** - `69022ab2b`, `src/mm3/mm3_main.cpp`. When `admit`'s pick and `load`'s pick differ (the
`from` can move), `load_state`'s no-landed-read branch posts and waits for the other file and **moves
the bytes out** of the fetch, leaving a done-but-empty `Fetch` in `live_`. The next `reap_restores()`
filed those empty bytes under `fetched[bin]` and printed the "read a saved conversation's file (0.00 GB
...)" line - the very symptom the previous round's additional-bug commit `f0e6727fd` fixed for the
normal path, still reachable here. `has_fetched(bin)` then returned true on an empty entry, so the next
request for that bin was not deferred and `load_state` fell through to an inline `fopen` - a one-shot
loss of the off-thread benefit plus a misleading log line.

The fix: `reap_restores` now skips a husk - an `ok` fetch whose bytes are empty:

```cpp
if (f->ok) {
    if (f->bytes.empty()) continue;   // (a husk: load_state took this read's bytes itself)
    ...
}
```

This is safe because an `ok` read always has non-empty bytes (`read_file` rejects an empty file), so
`ok` + empty can only be a husk (bytes moved out by `load_state`). No `fetched` entry is filed
(`has_fetched` stays false, so the next request for that file posts its own read - off-thread, as it
should be), and no 0.00 GB line is printed for a read the request already parsed. The one-conversation
`serve()` loop is unaffected (its bare `reap()` discards husks rather than filing them). The review
notes this is "not a correctness bug" (the inline fallback reads the file and gives the same state) -
it is fixed because it is cheap, and because the card runs check that log line (REPORT items 1-3): with
this fix, a 0.00 GB line on that path now means a real bug worth investigating, not a husk.

## Finding 5 (nit): GLM - the port introduces three new `-Wmissing-field-initializers` warnings

**Changed** - `6116b79ac`, `src/program/generate.cpp`. `Pending` gained the `restore_bin` field, but
three of the four `pending.push_back({...})` sites still passed 14 of 15 initializers - the `reader`
branch, the no-context branch and the elastic branch - so GCC warned under `-Wextra` (which
`maya_warnings` carries, `CMakeLists.txt:335-343`). A `-Werror` build (`MAYA_WERROR=ON`) would break on
them. The fix: pass an explicit empty `restore_bin` (`{}`) as the 15th initializer at the three sites.
The fourth site (the defer branch) already passed `rbin`. Verified: the three `Pending::restore_bin`
warnings are gone; only the pre-existing `Slot::data` warnings remain (those are in the base
`e2ff0752`, not introduced by this branch).

## Tests run (CPU-only, one at a time)

The plan names each engine's own restore test; the four were rebuilt fresh this session and run one at a
time, all ok (each creates its temp dir under the cwd - `scratch/` - and removes it; no GPU):

- `ds4_restore_test` - ok.
- `mm3_restore_test` - ok.
- `glm_restore_test` - ok.
- `ik2_restore_test` - ok.

These pin the pool's rules without a GPU or a model: the read runs on the worker's thread and not the
caller's (a gated reader pins the thread, not a timing), `wait` names one read and not the queue behind
it, `find`/`in_flight`/`reap`/`flush`/`wait_any`, a failure propagates with its words, the notify fires
on the worker's thread, and the destructor drains then joins. They do NOT cover the engine wiring
(defer -> land -> re-admit, the drop-on-failure path, `fetched` consumption, DS4's deferred list, the
GLM reader's wait and its file-overload fallback, the MM3 husk skip) - that coverage is the manager's
card runs only.

## Builds (compile-checked, no GPU run)

Each changed translation unit was recompiled on the build's own line (`scratch/build-ds4`, the box's
configured CUDA build - compiled, not run):

- `src/program/generate.cpp` (GLM `maya`, fixes 1 and 5): compiles; the three new
  `-Wmissing-field-initializers` warnings on `Pending::restore_bin` are cleared, only the pre-existing
  `Slot::data` warnings remain. The `maya` link needs the CUDA driver for `libmaya_mmq.a`'s
  `cuGetErrorString` - a pre-existing gap in this box's link line (noted in the REPORT's Open
  questions; `maya-ds4` avoids it). The link was verified by adding the driver stub with
  `--no-as-needed` temporarily and reverting it (environment-specific, not part of the fix). No engine
  binary was executed.
- `src/ds4/ds4_restore.hpp` (DS4, fix 2): included by `ds4_main.cpp`; `maya-ds4` compiles and links
  (`saguaro-ds4`, build exit 0), no new warning.
- `src/mm3/mm3_main.cpp` (MM3, fix 4): `maya-mm3` compiles and links (`saguaro-mm3`, build exit 0), no
  new warning.
- `src/ik2/ik2_restore.hpp` (IK2, fix 3): comment-only; `ik2_main.cu` compiles under the build's own
  nvcc line (exit 0, 0 errors, only the pre-existing #177-D warnings outside the changed regions).
- `src/program/glm_restore.hpp` (GLM, fix 1): comment-only; included by `generate.cpp` (`maya`),
  compiles.

## GPU card runs left to the manager

The report's list (REPORT items 1-5) stands, and the previous FIX-REPORT's additions stand (the DS4
deferred-list check, the GLM `SAGUARO_GLM_SLOT_FAST=1` racing-save check, and the GLM parity with the
flag on). None done here - no GPU was touched. The new run for finding 1 is item 6:

1. **DS4** - a displaced 100K conversation restored beside four decoding chats (`--parallel`): the log's
   "read a saved conversation's file (... off the serve thread)" line (with the real size, not 0.00 GB),
   the other chats' tok/s unchanged across the restore, the restored request's `DONE ... reused`
   unchanged, a GENI (picture) request still reading inline, a second request behind a deferred one
   admitted while the deferred read is in flight, and - the engine ending on a QUIT with a restore read
   in flight - a clean shutdown (finding 2's fix: the notify is covered by the flush, no UAF).
2. **MM3** - the same beside `--parallel`, plus: a STOP and a QUIT during a deferred read are taken
   within the 25 ms poll (not held past it by the read), and the Windows/inline path is not taken on
   Linux. The "read a saved conversation's file" line carries the real size and never a husk's 0.00 GB
   (finding 4's fix).
3. **GLM** - the same beside `--parallel` / `SAGUARO_GLM_SEQS`, plus: a request whose snapshot or
   checkpoint covers more than the slot is not needlessly deferred (the speculative pick), the
   none-running wait (`wait_any`) does not spin or miss a line, and **with `SAGUARO_GLM_SLOT_FAST=1`:
   displace a conversation and immediately continue it** (the restore racing the slot's background save
   - the window is the whole write) - the worker's reader waits for that write first, as the baseline's
   `slot_load(path)` did, and the conversation comes back instead of the slot being dropped with it.
4. **IK2** - a displaced conversation restored on the one-conversation path: the read-back line, the
   `DONE ... reused` unchanged. (The `--parallel` path keeps conversations resident and reads none
   back, so there is no card run owed there for the restore.)
5. Each engine's parity: the restored conversation's answer bit-for-bit what the inline read gave (the
   bytes are the same bytes, so this should hold - it is the acceptance proof). For GLM, run the parity
   with `SAGUARO_GLM_SLOT_FAST=1` as well, so the racing-save path is covered by the parity check too.
6. **GLM cross-split restore (NEW - finding 1; this is the run that would have caught it, and it must
   not be skipped if the RAM-overload path is kept).** Save a conversation to a slot under one layer
   split, then restore it under a different split (e.g. change the free VRAM / split between the save
   and the load, or set the split via the elastic path), and check the conversation comes back (the
   baseline's `ANY_SPLIT` behaviour) rather than the slot being dropped with "taking a conversation back
   failed". Pair it with the item-5 parity check under the same split change. This is the cross-run case
   the port had lost: the RAM overload's exact-split check rejects such a slot, and finding 1's fix is
   what makes `slot_load_file` fall back to the file overload's `ANY_SPLIT` path for it.