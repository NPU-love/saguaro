# REVIEW-RESULT - slot-picture-saves (the 1.3.7-rc1 restart-saves / vision-smoke `disk` gate fix)

**Verdict: MERGE.**

Scope note: REVIEW-BRIEF.md:2 names the base `c2791f85b8da77b6ca7d16b030b5771f3d7ce9c2` - that is HEAD itself (the
branch's REPORT commit `c2791f85b8`), so the brief's stated range is empty. This review covers the feature range the
plan and report name: `git diff da6bf91c61..HEAD` (3 commits: `2b2a634c54` the fix, `b32b7327ae` the test,
`c2791f85b8` the REPORT; 4 files, +192/-19), read-only against PLAN-slot-picture-saves.md and
REPORT-slot-picture-saves.md. **No correctness bug.** The fix ports the main context's picture-save/restore mechanism
to batch slots exactly as the plan asks: the slot keeps its conversation's picture keys, every save path carries them,
the save paths' `sl.img` skips are dropped, and every reuse path still refuses a picture slot by tokens alone. Text
conversations' behaviour is byte-identical (their keys are empty at every changed site). The plan's two named test
modules re-ran green here (131 + 191 checks, rc 0, CPU-only build), reproducing the report's counts including the 4
new picture checks. No findings at nit level or above; three INFO observations (section 7), none a regression and
none in the plan's scope. The manager's card list (section 8) stands as the report wrote it.

## 1. The fix, verified hunk by hunk (generate.cpp unless noted)

- **`BSlot.imgs` (16217-16219)** - the slot's conversation picture keys, what the main context keeps as `live_imgs`;
  `ImgKey` is `strata::core::ConversationImageKey` (2465). Set at the two admission paths - `adm_admit`:
  `sl.imgs = j.imgs` (21641, after the `sl = BSlot{}` reset at 21632) and the slot-takeover admit path:
  `sl.imgs = live_imgs` (28403, beside `sl.img = !live_imgs.empty()`); cleared at the two release paths - `slot_end`'s
  `!keep` (17912) and `keep_stopped_read` (20413, beside its pre-existing `sl.img = false` at 20410). The `keep`
  path (17909) retains ids and keys together. A released slot can keep a stale `img = true` (pre-existing, unchanged)
  but `imgs` is cleared and every consumer of the stale pair requires `cached` (false after release, 17908), so it is
  inert; every re-admission resets both (21632, 20410-20413, 28402-28403).
- **The saves carry the keys** - `persist_slot` passes `sl.imgs` to `turn_capture` / `park_body` (19208-19210, in place
  of the removed `static no_imgs`) and to the `already_saved` evict-skip check (19167). `ParkFrom`'s field order
  (12865-12872: ids, imgs, checks, cvec, loop_key, slot) matches the aggregate initialisers. `turn_capture` /
  `park_body` feed `f.imgs` into the capture's `ConversationView`s, `h.adopt_imgs` (13295) and
  `conversations.drop_superseded` (13369) - the main context's own proven mechanism (it passes `live_imgs` at 28584
  and 28916), so the slot path now writes the same file shape 1.3.6's main-context picture saves wrote.
  `already_saved` compares the file's `live.imgs` against the slot's (session_dir.cpp:885), so the evict-skip is
  correct for picture slots (its only production caller, 19167, is the updated one).
- **The save paths' `sl.img` skips are dropped** - the `sl.cached` computation (17908: a picture slot stays a cache),
  `turn_tick` (23432), the exit save (28892) and the `persist_slot` `others` list (19155-19156). The `others` change
  is the right direction: a picture slot is now *excluded* from `others` (`bs[c].cached && !bs[c].img`), because
  another slot "holding" its tokens proves nothing - two pictures share the placeholder tokens (slot_persist.hpp:20-28;
  the exclusion only makes saves more likely, the safe direction; for text slots `cached && !img` is `cached`, as
  before). Exit-save accounting: `on_disk` tests the slot's own `TurnHold` (28867-28870, 28894), not a cross-slot
  token search, so two same-token picture slots cannot shadow each other there; a picture slot whose ids equal the
  live conversation is skipped at 28893 because the live path saves it with `live_imgs` (28916); `est_bytes` counts
  picture slots (28896), so the exit budget covers them.
- **Every reuse path still refuses a picture slot by tokens alone** - the slot-source scan's `idle_source` gains the
  explicit `!sl.img` (24861; necessary because `cached` no longer implies it - and the scan is text-only anyway at
  24856); `adm_deepest_slot`'s `usable` (20523) and `admit_reuse::pick`'s pictures rule (admit_reuse.hpp:75, :88);
  `adm_held` (20555); `adm_prepare`'s `held` (20917) and `j.resume` (20966); the fast lane (`r.img` refused at
  21734, `same_conv` at 21754); `slot_solo`'s park-skip (25164); `live_in_slot` (28881) and the main turn save's
  `in_slot` (28574); the long-prompt fast path (21036). A full `.cached` sweep found no consumer where a now-cached
  picture slot changes a reuse decision: the remaining `cached` readers are save paths (intended) or reset sites.
- **`adm_saved` matches by tokens AND picture hashes** (20609-20654) - `conversations.best(ids64, imgs, ...)` (20615,
  20646; conversation_cache.hpp:466-490 via `conversation_prefix` at :282-294: a saved conversation matches only when
  every one of its keys is matched in order by the request's, so a token-only lookup never matches a picture file and
  a different picture's key never does) and `sdir->fetch(ids, imgs, ...)` (20632; session_dir.cpp:1066-1077 via
  `match` at :851-856, the same rule). The single call site passes the request's keys (`adm_saved(next, j.imgs, ...)`,
  20922); `j.imgs` is empty for a text request (`adm_load_images` runs only for `j.r.img`, 20887-20890). The reader
  pool's pre-read stays token-based and is safe: `prefetch_ids` refuses GENI/BGENI (session_dir.cpp:1021), and the
  inline `submit_fetch` (20619) fires only when `best_tokens(ids, {}, ...)` beats `beat` - a text file's match, whose
  prefix is causally valid for the picture request (the picture sits in the request's new part; `conversation_prefix`
  skips request images starting at or past the conversation's end, :289). The job result resolves with `imgs = {}`
  (session_dir.cpp:989) - recorded as INFO-3.
- **Key construction is identical on both sides** - the slot path's `adm_load_images` (20832-20839) and the main
  context's restore (24574-24581) both compute `fnv1a(grid)` then fold the server's `img_keys` (or the embeddings'
  rows when the server sent none), so a slot save's keys and a follow-up request's keys are the same values - the
  hash-checked restore matches what the save wrote.
- **`slot_persist.hpp`** - comment-only: the contract line drops "pictures" from the reasons `cached` is false
  (:16-17), which is exactly what 17908 now does. No code change.

## 2. Behaviour unchanged where the plan requires it

- **Text conversations are byte-identical**: `sl.imgs` is empty for every text slot, so each changed site reduces to
  the old code - `ParkFrom{sl.ids, {empty}, ...}` vs the old `no_imgs` (19208-19210), `already_saved(..., {}, ...)`
  (19167), `conversations.best(ids64, {}, ...)` / `sdir->fetch(ids, {}, ...)` (20615, 20632, 20646), the `others`
  condition for a text slot (`cached && !img` == `cached`), and the dropped skips are no-ops while `img == false`.
- **No OFF switch exists and none is owed** - this is a bug fix, unconditional. With `--session-dir` off the save
  paths are inert (`persist_slot` returns at 19149, `turn_tick` at 23417, the exit save needs `sdir` at 28846); with
  `o.prompt_cache <= 0` `adm_saved` returns at once (20611). One deliberate new capability: a picture request's slot
  admission can now restore the *same picture's* conversation from the RAM cache (20615/20646 with keys - before, the
  `{}` lookup never matched a picture conversation, so picture conversations never came back in slot admission at
  all); token-only lookups still never match, which the new test's third check pins.
- **The plan's Bar** - "text conversations' saves unchanged (the 120 s delay, exit flush)": the delay/flush machinery
  (SessionDir write-behind, `cancel_turn`) is untouched by the diff; the exit flush now also writes picture slots,
  which is the fix's point. "Off-card tests green": section 5.

## 3. Locks, threads, stdout

The diff adds no lock, no thread and no output line. `already_saved` / `turn_in_flight` (19167, 19173) and
`submit_fetch` / `take_fetch_job` (20616-20620) take SessionDir's `mu_` from the serve thread with no other folder
lock held - `persist_slot`'s `ConvSyncScope` (19204) comes after the `already_saved` call and is a stream-sync scope,
not a folder lock; no nested acquire of a non-reentrant lock. `BSlot.imgs` is serve-thread-only: `bs` is touched by
neither the stdin reader (which reaches only `in_shared` / `sdir`, 15358-15368) nor the folder's writer / reader-pool
threads. No stdout interleaving change (no new lines; the `already saved` / `saving slot` lines are pre-existing).

## 4. The generated-file rule

`serve/qfn_engine.py` is not in the diff (the report states it is untouched, and the 4-file stat confirms) - moot.

## 5. Tests - re-run here, one module at a time, CPU only

Build `scratch/build-slot-picture-saves` (the report's; `ninja -n`: no work to do, binaries current with HEAD;
`SAGUARO_ENABLE_CUDA/HIP/SYCL=OFF`, `GGML_CUDA=OFF`, `SAGUARO_BUILD_CONVERSATION_TESTS=ON` - no GPU touched).

- **`turn_save_test`: 131 checks passed, rc 0** - the report's count reproduces, the 4 new picture checks among them.
  The new block (turn_save_test.cpp:475-528) pins the fix at the mechanism level: a 2000-token conversation whose
  tokens [1500,1564) are `<|image_pad|>` and whose live state and checkpoint carry one `ConversationImageKey` at 1500
  is saved at its turn (label "slot1", as the engine's slot saves do); a fresh SessionDir (the restart) then resolves
  three follow-ups - the same picture's key restores it (2000 tokens, ids and imgs equal to what was saved), another
  picture's key at the same placeholder start is NOT reused, and a token-only lookup does not match either. The
  placeholders ride the live state AND its checkpoint (:494-497), so the another-picture refusal is pinned by the key
  alone - tokens and all matching - which is the case the fix turns on (two pictures share those tokens). The block's
  env reset (MIN_TOKENS/DELAY_S back to 0, :478-479) is necessary and correct: the preceding block leaks 3200/60
  (:445-446) and the SessionDir ctor re-reads env (session_dir.cpp:145,149), which would otherwise refuse the
  2000-token save as shorter than 3200.
- **`session_dir_test`: 191 checks passed, rc 0** - the report's count reproduces.
- **`slot_persist_test` not run**: the plan names the session/turn-save tests; the `slot_persist.hpp` change is
  comment-only (verified: the whole diff is the two doc-comment lines at :16-17), so there is no behaviour the module
  could report differently.
- **Coverage boundary (disclosed in the report, not a finding)**: the test pins the SessionDir save/restore mechanism
  the fix relies on; the engine-side wiring (`BSlot.imgs`, `persist_slot` / `adm_saved` passing the keys, the dropped
  skips) is not exercised off-card - `generate.cpp` needs a GPU to build. The report's syntax-check claim
  (CUDA 13.1 + fetched ggml headers, zero diagnostics) is taken as disclosed; the card box must compile it (section
  8). The exit-save path writes through the same `turn_capture` / `write_turn` mechanism the test exercises.

## 6. Paths, secrets, commit hygiene

No paths outside the repo and no secret-shaped strings in the diff (scanned: `/etc|/home|/root|/var|/data|/opt|/tmp|
password|secret|api[_-]?key|PRIVATE KEY` - zero hits; the REPORT's prose cites no host path either - the mortar
`/tmp` log path is the PLAN's, untracked). Per-part commits touch exactly their named files (`git show --stat`:
`2b2a634c54` -> generate.cpp + slot_persist.hpp, `b32b7327ae` -> turn_save_test.cpp, `c2791f85b8` -> the REPORT
only); no Co-Authored-By / Claude-Session / Assisted-by / Signed-off trailer in any of the three; the PLAN is
untracked (excluded past info/exclude:1128) as the report states; the REPORT is force-added the house way.

## 7. Observations (INFO - no action owed, nothing blocking)

- **INFO-1**: a *different* picture with *identical* placeholder tokens taking over a picture slot whose conversation
  was never turn-saved loses the old one: the takeover save is skipped because `slot_ids_continue(next, sl.ids)` is
  true by tokens alone (20930; slot_persist.hpp:24). Not a regression - before the fix every picture conversation was
  lost the same way (the slot was skipped at every save path) - and out of the plan's scope ("drop the `sl.img` skips
  on the SAVE paths only"; making the continuation check key-aware would extend it). The gate scenario (turn save,
  restart, hash-checked restore) is covered.
- **INFO-2**: `adm_decide`'s `own` now counts a picture slot's token overlap (20033 - before, picture slots were never
  cached, so `own` was 0 for them). Routing-only: `slot_admit_direct` (batch_read.hpp:128-131) is a pure comparison,
  the admission refuses token resume from a picture slot (20917, 20966) and restores only through the hash-checked
  lookup, so no wrong-answer path; a same-picture follow-up's `own` is the genuine prefix.
- **INFO-3**: the fetch job's result resolves with `imgs = {}` (session_dir.cpp:989) and the inline `submit_fetch`
  passes `{}` (20619) - safe as analysed in section 1 (text-only prefetch, causally valid text prefixes), recorded
  because the fix's comment at 20617-20618 depends on it.

## 8. The manager's card list

The report's list (REPORT-slot-picture-saves.md:83-89) stands as written and complete: (1) the engine build
(CUDA/HIP) must compile `generate.cpp` after the fix; (2) the vision-smoke `disk` step on a CUDA host, reporting the
exact "read back" / "restored N tokens" lines and the per-request reuse for the same-picture and another-picture
follow-ups (the read-back anchor - `sess_event=read`, session_dir.cpp:1204, rendered by serve/qfn_engine.py:870 as
"reading ... conversation back from disk" - and the reuse line at generate.cpp:28625-28626 were both verified at the
cited lines); (3) optionally the `release_gate.py` restart-saves step if the manager asks. This review adds nothing
to it.

---

This review's runs, off-card CPU only, one at a time: `turn_save_test` 131 checks rc 0, `session_dir_test` 191 checks
rc 0 (the build's binaries, current with HEAD per `ninja -n`). The C++ engine change was read, not compiled
(`generate.cpp` needs the card box; the report's syntax-check claim stands as disclosed). No GPU touched (no CUDA/HIP
binary, no engine, no `nvidia-smi`); no sub-agents; no questions asked; relative paths only, no `cd`, no `git stash`,
no `git add -A`. REVIEW-RESULT.md is the only file written and committed (force-added past the shared info/exclude
that names it at line 42, the house way); nothing else edited or committed; scratch files under `scratch/`
(review_generate.diff, review_full.diff, review_turn_save.stderr, review_session_dir.stderr).