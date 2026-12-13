# REVIEW-RESULT - port-convcache-publish (1.3.8, Strata #9486's transactional ConversationCache::put)

**Verdict: MERGE.**

Scope: `git diff cde67168cba1de508992100b75664a22f5af2f84..HEAD` (4 commits: `74d1738b91` the fix, `bfd7909f47`
the test + CMake, `073050a4e1` NOTICE, `83da38c2e5` the REPORT; 5 files, +239/-4), read-only against
PLAN-port-convcache-publish.md and REPORT-port-convcache-publish.md. **No correctness bug.** The fix ports Strata
#9486 (open on Niko1221/Strata - I fetched its diff with `gh pr diff 9486`, scratch/review_upstream_9486.diff, and
it matches the report's description: +114/-2 over CMakeLists, conversation_cache.hpp, the new publication test)
and adapts it correctly to this tree's two differences: `entries_` is a `deque<shared_ptr<SavedConversation>>`
(the two-step default-construct-then-move-assign at conversation_cache.hpp:683-685 is genuinely needed - the naive
`push_back(make_shared(std::move(image)))` moves the image before the deque's block allocation is attempted, which
is exactly what the negative control catches) and this tree keeps `stamps_`/`disk_` beside `entries_`/`serials_`
(all four published under one counted undo, :676-693). Behaviour with the cache disabled is unchanged (the change
is inside `put()`'s publish section, after the `enabled()`/budget refusals at :665); with the cache on, the success
path stores the same state as before (section 2). Every test module the report names re-ran green here, one at a
time, CPU-only, reproducing its counts exactly, including the negative control on the pre-fix header (section 5).
Three INFO observations (section 6), none blocking. The manager's card list (section 7) stands as the report wrote
it.

## 1. The fix, verified hunk by hunk (conversation_cache.hpp, put() at :662-698)

- **Serial first, outside the try** (:676): `serials_.push_back(next_serial_)` - if this allocation throws, nothing
  else has been pushed, so no undo is owed and the exception propagates with the cache and the caller's image
  untouched. Correct.
- **The counted undo** (:677-692): `in` counts 1 stamps_, 2 also disk_, 3 also entries_; the catch pops exactly what
  went in (entry, disk, stamp, serial) and rethrows. Each case checks out: a throw in `stamps_.push_back` leaves
  `in == 0` -> pops the serial only; a throw in `disk_.push_back` -> `in == 1` -> pops stamp + serial; a throw in
  `entries_.push_back` - whether from `make_shared`'s allocation (the shared_ptr was never pushed) or the deque's
  own block (push_back's strong guarantee: no effect) -> `in == 2` -> pops disk + stamp + serial. `pop_back` on all
  four deques is noexcept, so the catch cannot rethrow-during-unwind. `next_serial_` advances only at :693, after
  all four are in - a failed put leaves the counter unburned, so the retry (which the test exercises, test.cpp:73)
  parks under the same serial. Before the fix, `serials_.push_back(next_serial_++)` burned the serial on the throw
  path too, and the deques were left out of step with the already-moved image.
- **The image moves last** (:683-685): the entry is pushed default-constructed and the image is move-assigned into
  it only after the push succeeded. This is the adaptation upstream's tree does not need (its `entries_` holds
  values, so `push_back(std::move(image))` moves during in-place construction, after the allocation). Here the
  naive form would move the image inside `make_shared` *before* the deque's block allocation is attempted - the
  report's negative control (before=31 nth=2, the 32-entry libstdc++ block boundary) proves the test catches that
  shape, and I reproduced it: the pre-fix header fails at exactly `before=31 nth=2`, rc 1.
- **The move-assignment cannot throw here**: `SavedConversation` (:234-279) declares no destructor and no copy/move
  operations, so its implicit move assignment moves every member; the members are `std::array`/scalars/`std::vector`
  and `ConversationBuffer`s whose move assignment is explicitly noexcept (conversation_buffer.hpp:177). A future
  member with a throwing move assignment would be caught by the `in == 3` undo for the deques (only the caller's
  image would be partially moved) - the report records this in its Open questions, correctly.
- **Success path** (:693-697): unchanged shape - `size_live_`, `bytes_ += n`, `tokens_live_ += entries_.back()...`
  read the just-pushed entry, same as before.

## 2. Behaviour with the feature OFF / unchanged-output requirement (the plan's switch rule)

- The plan owes a default-off switch only for output-changing parts. There are none: on success the four deques
  hold the same values and `next_serial_` the same value as before (the entry's content is identical - default
  construction applies the same default member initialisers the move assignment then overwrites for every member,
  and the move assignment of a member with no user-declared operations equals the move construction's end state).
  The only behavioural change is under a real `bad_alloc` inside the publish: corrupted deques + a moved-out image
  -> a clean throw with all four deques, the serial counter and the caller's image whole. That is the bug being
  fixed, not a feature; upstream says the same ("Nothing. Always on." - the report quotes it, and the fetched PR
  diff shows the unconditional form). With `--conversation-cache` off, `put()` returns false at :665 before any of
  the changed code. No switch is owed - the report's argument holds.
- The test target is registered under `SAGUARO_BUILD_CONVERSATION_TESTS` (engines/qfn/CMakeLists.txt:165, option
  default OFF at :159), so the default build is untouched by the diff except the header itself.

## 3. Locks, threads, stdout

- The diff adds no lock, no thread and no output line to library code. `put()` takes no mutex before or after (the
  class's cross-thread figures - `size_live_`, `budget_live_`, `hold_growth_` - are atomics, unchanged at :727-728);
  no nested acquire of a non-reentrant lock anywhere in the change.
- The new push order is *safer* for the class's concurrent readers than the old one, an incidental improvement
  worth recording: every reader (`list` :441-442, `best` :471-484, `index_of` :524-526, `find` :537-539) bounds its
  loop by `entries_.size()` and then reads `serials_[i]`/`stamps_[i]`/`disk_[i]`. Before, a reader interleaving
  between `entries_.push_back` and `serials_.push_back` read `serials_[i]` out of bounds (the transient window);
  now `serials_`/`stamps_`/`disk_` are always at least as long as `entries_`, so those reads are in bounds even
  mid-put. `size_live_` still updates only after the full publish, so the beat thread's count never sees a partial
  put (as before).
- No stdout interleaving change: the only new `printf`s are the test's own failure lines (test.cpp), which run in a
  standalone test binary.

## 4. The generated-file rule

`serve/qfn_engine.py` is not in the diff (the 5-file stat: NOTICE.md, the REPORT, CMakeLists.txt,
conversation_cache.hpp, the new test) - nothing regenerated, nothing owed.

## 5. Tests - re-run here, one module at a time, CPU only

The report's build (`scratch/build-convcache`, configured from this worktree's `engines/qfn`,
`SAGUARO_BUILD_CONVERSATION_TESTS=ON`, `SAGUARO_ENABLE_CUDA=OFF`; `ninja` on the six targets: no work to do,
binaries current with HEAD) - I also compiled the publication test fresh from HEAD's source with
`g++ -std=c++20 -O2 -I engines/qfn/include` and re-ran it: same result.

- `conversation_cache_publication_test`: **PASS** - "1120 cases, 148 injected failures, all consistent", rc 0. The
  report's numbers reproduce exactly. The test really exercises the change: a global `operator new` fails the nth
  allocation of each `put` in turn (140 cache sizes x 8 failure points, past the deques' 32/64-per-block libstdc++
  boundaries), then checks the cache (size, bytes), the caller's image (ids, gdn) and a working retry, plus that
  every earlier entry still answers under its own serial via `best`/`find` (test.cpp:64-96).
- **Negative control, reproduced independently**: the same HEAD test source compiled against the pre-fix header
  (`scratch/prefix-include/strata/core/conversation_cache.hpp`, which I verified is byte-identical to
  `cde67168:engines/qfn/include/strata/core/conversation_cache.hpp`) **FAILS** rc 1 at `before=31 nth=2` - exactly
  the report's claim, exactly the deque-of-shared_ptr case the port's two-step publish exists for.
- `conversation_cache_test`: **4864 checks passed**, rc 0 (report: reproduces).
- `session_save_reclaim_test`: **124 checks passed**, rc 0 (reproduces).
- `park_release_test`: **25 checks passed**, rc 0 (reproduces).
- `host_pressure_test`: **92 checks passed**, rc 0 (reproduces).
- `loop_adapter_test`: **344 checks, 0 failed**, rc 0 (reproduces).
- `tools/check_non_linux.py`: **rc 0** - "30 of 31 source(s) checked, 1 skipped"; the skip is mtp.cpp's
  pre-existing ggml.h/llama.cpp-checkout skip, unrelated (reproduces).
- Coverage completeness: grepping the test sources for `.put(` finds exactly these six modules - the report's claim
  that they are every test source exercising the touched function holds.
- `nvcc`/`hipcc` `-fsyntax-only`: not applicable, as the report states - neither compiler exists on this box
  (`command -v` finds neither) and no `.cu`/`.cuh` includes `conversation_cache.hpp` (grepped); I re-ran the
  report's include-chain check myself: a TU including `strata/program/admit_reuse.hpp` (which includes the touched
  header at admit_reuse.hpp:18) passes `g++ -std=c++20 -fsyntax-only`, rc 0.

## 6. Paths, secrets, commit hygiene

- No paths outside the repo and no secret-shaped strings in the diff (scanned `/etc|/home|/root|/var|/opt|password|
  secret|api[_-]?key|PRIVATE KEY|token=` - zero hits; the only URLs are the two GitHub project links the NOTICE and
  the test header credit, which the plan asks for).
- Per-part commits touch exactly their named files (`git show --stat`: `74d1738b91` -> the header only,
  `bfd7909f47` -> the test + CMakeLists only, `073050a4e1` -> NOTICE.md only, `83da38c2e5` -> the REPORT only); no
  Co-Authored-By / Claude-Session / Assisted-by / Signed-off trailer in any of the four (grepped the log messages);
  the REPORT was force-added past the shared info/exclude the house way, as its commit says.
- The MIT credit is in NOTICE.md beside the #9449 entry in the house style (the plan's "Credit MIT code in NOTICE"
  requirement - met, and the credit names both #9486 and the #5530/aktalascloud origin the fetched PR confirms).

## 7. Observations (INFO - no action owed, nothing blocking)

- **INFO-1**: the publication test does not directly pin the `stamps_`/`disk_` rollback - those two deques have no
  accessor the test reads (`Match.parked_at` carries a stamp but no check asserts its value), so a hypothetically
  wrong undo of those two would pass the test. Inherent to porting upstream's test shape (its tree has only
  entries_/serials_) to this tree's four deques; the rollback code at :687-690 is symmetric and correct by review,
  and the retry + per-entry serial checks would catch any desync that reaches `entries_`/`serials_`.
- **INFO-2**: the REPORT's "The fix is the pattern `put_exchanged()` already had" refers to upstream's
  `put_exchanged` (the fetched PR's comment says "as put_exchanged below"); our tree has no `put_exchanged`
  (grepped). Read in context the sentence is about the upstream pattern and is accurate; noted only because a
  reader of our tree alone would look for a function that is not here.
- **INFO-3**: upstream #9486 is still open (verified via `gh pr view 9486 -R Niko1221/Strata`); the report's
  "re-diff if it is revised" note stands. Our port's adaptations (the shared_ptr two-step, the stamps_/disk_ undo)
  are ours and would survive an upstream revision; the port stands on its own audit either way.

## 8. The manager's card list

The report's list (REPORT-port-convcache-publish.md:86-94) stands as written and complete for an off-card port:
(1) the engine build (CUDA/HIP) after the fix - the touched header is host-only and in `generate.cpp`'s include
chain (admit_reuse.hpp:18, verified), so a clean card-side build is the only compile check owed, and neither
nvcc nor hipcc exists on this box; (2) the two conversation tests on the card box's build (CPU-only, seconds
each): `conversation_cache_publication_test` (expect "1120 cases, 148 injected failures, all consistent: PASS",
rc 0) and `conversation_cache_test` (expect "4864 checks passed", rc 0) - both reproduce here, so on the card box
they are a formality. Nothing beyond this is owed: no card test changes behaviour on the success path.

---

This review's runs, off-card CPU only, one at a time: the six test modules above (rc 0 each, counts reproduced),
`tools/check_non_linux.py` (rc 0), the negative control (rc 1 at before=31 nth=2, as claimed), a fresh
`g++ -std=c++20` compile + run of the publication test against HEAD's headers (rc 0), and an
`admit_reuse.hpp` include-chain syntax check (rc 0). The upstream PR was fetched read-only with `gh pr diff/view`.
No GPU touched (no CUDA/HIP binary - none exists here - no engine, no `nvidia-smi`); no sub-agents; no questions
asked; relative paths only, no `cd`, no `git stash`, no `git add -A`. REVIEW-RESULT.md is the only file written and
committed; nothing else edited or committed; scratch files under `scratch/` (review_upstream_9486.diff,
review-prefix-header.hpp, review_admit_tu.cpp, review_pub_test_head, review_pub_test_prefix).