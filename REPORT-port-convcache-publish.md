# REPORT-port-convcache-publish

**Plan:** `PLAN-port-convcache-publish.md` (port-convcache-publish, 1.3.8, shortlist-138 §3; base `saguaro/q1-rel-137`, worktree HEAD at start `cde67168cb`). Code-only.
**Branch:** `saguaro/q1-port-convcache-publish`.  **Commits:** `74d1738b91` (the fix), `bfd7909f47` (the test + CMake), `073050a4e1` (NOTICE), this report.

## The card

Strata #9486 (open; "[Engine] ConversationCache::put: publish the image as one transaction", +114/-2 over 3 files):
`ConversationCache::put()` stored the entry first and its serial second.  A `bad_alloc` in the second push left the
parallel deques out of step with the image already moved out of the caller's hands, so a later `find` / `index_of` /
`list` read the wrong conversation (FINAL state-corruption).  The fix is the pattern `put_exchanged()` already had
(upstream #5530, aktalascloud `d2fb1b9e4c`): push in an order where every step is undone when a later allocation
throws.  Upstream's own validation was MSVC/Windows; it adds `conversation_cache_publication_test` (every allocation
of a `put` failed in turn, 140 cache sizes x 8 failure points).

## Audit: it applies, adapted

Our `put()` (`engines/qfn/include/strata/core/conversation_cache.hpp:662`, the plan's cited 662-671) has the same
shape - `entries_.push_back(...)` then `serials_.push_back(next_serial_++)` - with two differences from upstream's
tree that the port had to absorb:

1. `entries_` is a `deque<shared_ptr<SavedConversation>>` (upstream: `deque<SavedConversation>`).  The naive port
   `entries_.push_back(std::make_shared<SavedConversation>(std::move(image)))` still loses the caller's image when
   the deque's own block allocation throws: `make_shared` moves the image first, and the failed `push_back`'s
   strong guarantee only spares the deque, not the already-moved image.  The port therefore pushes a default-constructed
   entry and move-assigns the image into it as the last step (the move assignment allocates nothing, so it cannot
   throw into a half-published state).  The negative control below (before=31 nth=2 - exactly this case, at the
   32-entry block boundary) shows the test catching it.
2. This tree keeps two more parallel deques beside `entries_`/`serials_`: `stamps_` (the park clock) and `disk_`
   (conversation_cache.hpp:707-708), pushed right after the serial.  All four are published under one undo.

## What changed

**`engines/qfn/include/strata/core/conversation_cache.hpp`** (commit `74d1738b91`, `put()` at :662): the serial goes
in first; `stamps_`, `disk_` and the (empty) `entries_` push follow inside one `try`, each counted (`in`); the image
is move-assigned into the entry only after its push succeeded; any throw pops back exactly what went in (entry, disk,
stamp, serial) and rethrows; `next_serial_` advances only when all four are in.  Success path stores the same state
as before (`size_live_`, `bytes_`, `tokens_live_` untouched in placement).  **No output-changing part, so no
default-off switch is owed** - same state on success, and under `bad_alloc` the change is corruption -> clean throw
with the cache and the caller's image whole and a working retry (upstream: "Nothing. Always on.").

**`engines/qfn/src/core/conversation_cache_publication_test.cpp`** + **`engines/qfn/CMakeLists.txt`** (commit
`bfd7909f47`): the upstream test ported to this tree's API (`live.ids`/`live.gdn` exist as-is; `best(prompt, images,
cvec)` and `find(serial)` match upstream's call shapes) and registered under `SAGUARO_BUILD_CONVERSATION_TESTS`
beside `conversation_cache_test`.  Its header comment records this tree's block sizes (entries_: 32 shared_ptrs per
libstdc++ block; serials_/stamps_: 64; the `before` loop runs past all of them).

**`NOTICE.md`** (commit `073050a4e1`): credit paragraph for Strata #9486 (its port of #5530, aktalascloud
`d2fb1b9e4c`; MIT License, Copyright (c) 2026 Strata contributors), in the house style beside the #9449 entry.

## Tests + results (off-card, one module at a time)

Build: `scratch/build-convcache` (cmake -G Ninja, `-DSAGUARO_BUILD_CONVERSATION_TESTS=ON`, CPU only; `scratch/` is
git-ignored).  No GPU touched.  The six test modules below are every test source that calls `ConversationCache::put`
(the touched function) - found by grepping the test sources for `.put(`:

- `conversation_cache_publication_test` (new): **PASS** - "1120 cases, 148 injected failures, all consistent", rc 0.
  Negative control: the same test compiled against the pre-fix header (`scratch/prefix-include`, the HEAD~2 file)
  **FAILS** rc 1 at before=31 nth=2 ("the cache or the image changed after an allocation failure") - the image moved
  with the deques out of step; the test pins the fix.
- `conversation_cache_test`: **4864 checks passed**, rc 0.
- `session_save_reclaim_test`: **124 checks passed**, rc 0.
- `park_release_test`: **25 checks passed**, rc 0.
- `host_pressure_test`: **92 checks passed**, rc 0.
- `loop_adapter_test`: **344 checks, 0 failed**, rc 0.
- `tools/check_non_linux.py`: **rc 0** - "30 of 31 source(s) checked, 1 skipped" (the skip is mtp.cpp's pre-existing
  ggml.h/llama.cpp-checkout skip, unrelated to this change).

`nvcc`/`hipcc` `-fsyntax-only`: **not applicable and not run** - neither compiler exists on this box, and no `.cu`
file includes the touched header (directly or via `admit_reuse.hpp`; grepped).  The header is host-only and compiled
clean by `g++ -std=c++20 -fsyntax-only` in every TU above, plus a TU including `strata/program/admit_reuse.hpp`
(generate.cpp's own include chain to it), rc 0.  `generate.cpp` itself is untouched; the full engine build stays with
the card box (house precedent).

## Open questions

- None blocking.  The fix is only observable under real allocation failure; the publication test is the pin (upstream
  notes it is "not tested under real memory pressure" either).
- Upstream #9486 is still open; if it is revised before merge, re-diff - but our port stands on its own audit
  (the shared_ptr/stamps_/disk_ adaptations are ours, not upstream's).
- The move-assignment step assumes `SavedConversation`'s move assignment cannot throw (it allocates nothing: vectors
  and `ConversationBuffer`'s explicitly-noexcept move assignment).  If a future member gains a throwing move
  assignment, the `in == 3` undo still keeps the four deques in step; only the caller's image would be partially
  moved - unreachable today, recorded here so the next change to `SavedConversation` sees it.

## Manager GPU list (<=5 min)

1. **Engine build (CUDA/HIP):** compile the engine after the fix - the touched header is host-only and in `generate.cpp`'s
   include chain (`admit_reuse.hpp:18`), so a clean build is the only card-side check owed (the off-card phase could
   not run nvcc/hipcc: neither is installed here).
2. **The two conversation tests on the card box's build** (CPU-only, seconds each): build with
   `-DSAGUARO_BUILD_CONVERSATION_TESTS=ON` and run `conversation_cache_publication_test` (expect "1120 cases, ...
   all consistent: PASS", rc 0) and `conversation_cache_test` (expect "4864 checks passed", rc 0).  No engine run or
   card test changes behaviour on the success path, so nothing beyond this is owed.

## Notes

Off-card only: no engine run, no card test, no `nvidia-smi`.  Stayed inside the worktree; scratch files (the build
dir, the pre-fix header copy, the two syntax-check TUs, the negative-control binary) under `scratch/`.  Relative
paths only; no `cd`, no `git stash`, no `git add -A` (the REPORT and PLAN are named in the shared info/exclude; the
REPORT is force-added past it, the house way).  `serve/qfn_engine.py` untouched (no re-extraction owed).  The PLAN
was not committed (it is untracked, as named in the exclude).  No sub-agents; no GPU code built or run.