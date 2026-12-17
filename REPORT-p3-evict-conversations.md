# REPORT-p3-evict-conversations - 1.4 P3 item 3: idle conversations (ranks 3/6) and saved RAM copies (rank 1) as Evictables

Base `bcd95ddcbc` (int-p3a review). Branch `saguaro/q1-p3-evict-conversations`. CPU only.

## Summary

- **Step 1 (`ef29c4d20f`)**: the new adapter `engines/qfn/src/program/evict_conversations.{hpp,cpp}` -
  MEM-7's conversation ranks as one pure module (the `idle_reclaim.hpp` / `vram_park_pick.hpp` pattern: no
  device, no clock, no environment - the serve loop passes what it knows). The step ids and ranks are read
  from the compiled give-way table (`saguaro::config::kGiveWayOrder`, `saguaro::config::kRecentS`), never
  retyped (D-002). 96-check CPU test.
- **Step 2 (`07adcd11ab`)**: the three reclamation paths in `generate.cpp` decide through the classes -
  behaviour kept until p3-grow-path hands the ranks to the Broker. `SAGUARO_ELASTIC_IDLE_S` stays read,
  noted at its read site for the P6 names CSV as replaced. Q19's pin allowlist gains the engine's one
  header (the pin's own scheduled update - P3-BREAKDOWN Q19).
- **Tests (the plan's three, CPU only, via ctest on a GPU-off configure)**: `evict_conversations_test`
  96 checks, `park_policy_test` 76, `park_release_test` 25 - all pass. The changed pin module
  `tools/test_gen_tuning_table.py`: 17 OK. `generate.cpp` `-fsyntax-only` rc 0 over the whole translation
  unit (CUDA 13.1 headers; no new warnings under `-Wall -Wextra`); `evict_conversations.cpp` clean under
  `-Wall -Wextra -Werror`.
- **No GPU anywhere:** no engine build, no card test, no `nvidia-smi`. The GPU work is listed for the
  manager below.

## The adapter (step 1)

`engines/qfn/src/program/evict_conversations.hpp` + `.cpp`, namespace `strata::program`:

- **`give_way_rank(id)`** + the id constants `kSavedRamCopies` / `kIdleVramOld` / `kIdleVramRecent` -
  the ranks come from `config::kGiveWayOrder` (1 / 3 / 6); an unknown id is -1 (a wiring error, not a
  silent default). The test pins the three reads against the table.
- **`ConvCand{slot, busy, holds, t0, turn_end}`** - one conversation as the give-way sees it. `busy` is
  the serve loop's whole "in use" set (active, reading, partial, queued / paused / being read / stopping):
  a busy conversation is never released. `idle_step(c, now_s, recent_s = config::kRecentS)` is the
  table's split: `None` (busy or holding nothing), `Old` (rank 3 - the turn ended MORE than `recent_s`
  ago, strict), `Recent` (rank 6 - within it; an agent between tool calls keeps its VRAM longest). The
  split reads `turn_end`, not `t0`; a caller-supplied window moves the bar (the compiled value is the
  default, not a hardcoded 120 - Q6 signed 120 s).
- **`idle_vram_pick(c, keep, admit, ag)`** - delegates to `vram_park_pick` over the candidates'
  busy/holds/t0: the admission's own slot by `admit_give`'s rule (one conversation never charged twice,
  q1-rc3-fixes), the idle ones coldest-`t0` first (D-002). The pick is today's pick - the rank split does
  not reorder a single pick (see "Notes" 2).
- **`IdleVram`** - the per-slot turn-end stamps the split reads (`note_turn_end` / `turn_end`), recorded
  by the serve loop where a slot's turn ends.
- **`SavedRamCopies`** over `RamCopyRec{serial, bytes, tokens, idle_s, on_disk, keep}` - the shape of
  `park_policy.hpp`'s `Entry` (minus `paused`, which `ConversationCache::Info` does not carry), so the
  two read alike. `clean` = on disk and not kept (rank (1) now); `write_first` = unsaved and not kept
  (LIFE-11: written first, counted only once the file is complete); `releasable` = the clean copies'
  bytes; `pick` = the coldest clean one, -1 when nothing is clean (write first).
- **`conv_key(ids)`** - FNV-1a over the conversation's tokens (the cache matches conversations by
  tokens, so a give and its return tie by it); 0 for no tokens.
- **`ReturnAfterGive(recent_s, family)`** - `saguaro_return_after_give_total{family}` (MEM-7, D-027): a
  give makes the conversation pending; a return within 2 x `recent_s` WITH bytes re-read counts, once
  (a return without a re-read is not the counted return and leaves the stamp until the window passes);
  a new give replaces the stamp; stale stamps prune. `info_key()` = `return_after_give_<family>`.

## The wiring (step 2, `generate.cpp`)

All sites carry a `p3-evict-conversations:` comment. Line numbers at `07adcd11ab`:

- **Declarations** (`:16705-16706`, right after `bs`): `IdleVram idle_vram(bs.size())` and
  `ReturnAfterGive return_after_give(config::kRecentS, "qfn")` - the family is the table's family key.
- **Turn-end stamps**: `slot_end` (`:18597`) notes every ending of a slot, kept or not - a kept slot's
  conversation is the cache's next candidate.
- **`vram_reclaim`** (`:24599-24636`): the candidates are `ConvCand`s (busy set, the card's hold, D-002's
  `t0`, the slot's turn-end stamp falling back to `t0`); the pick is `idle_vram_pick` - `vram_park_pick`'s
  rules over them, the same pick as before. After the park succeeds, the give is noted on the counter.
- **`ram_reclaim`** (`:24497-24576`): the slot pick is the same pick through the class
  (`idle_vram_pick(..., AdmitGive::Never)` - the admission's slot keeps its place here, as the replaced
  loop excluded it; `holds` is P124e's "big"). The slot path notes the give after its park. The cache
  eviction path calls `SavedRamCopies::releasable` over records built from `conversations.list()` (the
  `sdir->flush()` above is the write-first rule in action) and the clean bytes ride the line that path
  prints - the one observable addition, a clause on a diagnostic stderr line nothing parses (checked:
  `serve/`, `tools/`, `tests/`).
- **`slot_admit_fit`'s drop loop** (`:18531`): the give is noted after the drop's park (the conversation
  was saved to `--session-dir` first when there is one - `slot_drop_save`, LIFE-11).
- **The returns**: both restore sites note the return with the bytes re-read and, when it counts, print
  `INFO return_after_give_qfn=<n>` - the slot's after its `sess_event=restored` line (`:21629`, keyed by
  the saved conversation's own tokens), the main session's after its (`:26492`, key taken at `:26409`
  before the paused-branch could truncate `live`). The server folds any `INFO k=v` into `self.info`
  (`serve/qfn_engine.py:1209-1212`, `:1423-1430`) and `/metrics` spreads the engine's facts - verified,
  no server and no Monitor change (OBS-1: nothing new on the page).
- **`SAGUARO_ELASTIC_IDLE_S`** (`:340`): stays read and in charge of the elastic-idle parks; noted at
  the read site for the P6 names CSV as replaced by the table + `config::kRecentS` (the CSV is a future
  P6 artifact - this comment and this report are the note it will be built from). Nothing reads the value
  for the give-way ranks.
- **CMake**: the `strata` target (CUDA/HIP, `engines/qfn/CMakeLists.txt:1272`; Metal,
  `metal/CMakeLists.txt:149`) compiles `evict_conversations.cpp` and takes the top tree's `include/` for
  the compiled table - the crossing p3-engine-settings made, one line each. The test target sits beside
  `vram_park_pick_test` in the CPU test block (`SAGUARO_BUILD_TESTS OR SAGUARO_BUILD_CONVERSATION_TESTS`,
  not GPU-gated).
- **Q19's pin** (`tools/test_gen_tuning_table.py`): the allowlist gains exactly one file -
  `engines/qfn/src/program/evict_conversations.hpp`. The engine's other files still name nothing of the
  table directly (they go through that header); the scan, the generator, the test and the header itself
  stay pinned; no other check weakened. This is the pin's own scheduled update (P3-BREAKDOWN Q19: "this
  pin's update for the first job that includes the header").

## Test results

Environment: g++ (Debian 14.2.0) with the CUDA 13.1 toolkit headers, cmake 3.31.6, gmake; the CPU
configure `SAGUARO_BUILD_TESTS=ON SAGUARO_BUILD_CONVERSATION_TESTS=ON` with both GPU backends off (rc 0,
42.9 s first run). Build dir `scratch/build-cpu` (gitignored).

| run | result |
|-----|--------|
| `ctest -R "^(evict_conversations_test\|park_policy_test\|park_release_test)$"` | 3/3 passed (96 + 76 + 25 checks) |
| `python3 tools/test_gen_tuning_table.py` (the pin module this branch changed) | 17 tests OK |
| `g++ -fsyntax-only` over all of `generate.cpp` (full include tree + CUDA headers) | rc 0; no warnings naming any identifier this branch added |
| `evict_conversations.cpp` under `-Wall -Wextra -Werror` | clean |

The plan's "Run ONLY" list is the three above; the pin module ran because this branch changed it (a
changed test module must be verified - the same deviation shape the int-p3a review documented for the
claims-lib widening). No other test module was run.

## Rules checked

- **MEM-7 ranks (1)/(3)/(6)** - the adapter carries exactly the three conversation steps: `SavedRamCopies`
  (1, the RAM copies whose disk copy is clean), `idle_vram_old` (3, the turn ended more than `recent_s`
  ago) and `idle_vram_recent` (6, within it - the agent between tool calls keeps its VRAM longest). The
  ids and ranks are read from the compiled table, never retyped; the test pins the reads. MEM-7's write
  rule ("RAM copies not yet on disk are written first, then count as (1)") is `write_first`/`clean`, and
  the paths honour it where they act: `sdir->flush()` before the cache eviction, `slot_drop_save` /
  `persist_slot` before the drops and parks. MEM-7's "one log line per give" is the existing give line
  of each path (kept; the cache path's gained the rank-(1) clause). "Each evictable reports releasable
  bytes and a cost" - `SavedRamCopies::releasable` reports the bytes; the `Evictable` interface's
  `releasable()`/`cost_per_byte()` (`runtime/mem/include/saguaro/mem/evictable.hpp`) is the Broker's
  contract and lands with p3-grow-path, which walks the ranks over these evictables.
- **LIFE-10** (IDLE -> PARKED, the VRAM part to the host tier) - the release action stays the existing
  park path (`persist_slot` -> `park_body`; the lambdas' parks, their `BIDLE` lines and return codes are
  untouched). The adapter never offers an active or reading slot: `busy` excludes the whole in-use set
  (tested - `idle_step` None, `conv_releasable` false, the pick skips it under every `admit_give` mode).
- **LIFE-11** (PARKED -> SAVED, only once clean; unsaved written first, `Limits::keep_unsaved`
  park_policy.hpp:65) - `SavedRamCopies::write_first`/`clean` encode the rule (an unsaved copy is not
  rank (1) until its file is complete; a pinned or guarded copy never leaves); the paths write first
  where they act (above). `RamCopyRec` mirrors `park_policy.hpp`'s `Entry` so the two read alike.
- **PERS-1** (saves by default to `var/<model>/sessions`, off the scheduler thread via SessionDir's
  `writer_loop`; restores on the reader pool) - no new save path and no scheduler-thread write was added:
  the write-first rule defers to the session folder (the flush/`slot_drop_save` queue the write, the
  folder's `writer_loop` runs it off the scheduler, and only the folder's completed file makes a copy
  `on_disk`, hence rank (1)). The counter's returns are the existing restore paths.
- **D-027** (one compiled recency window for all families; a counter shows when it is wrong) - the split
  reads `config::kRecentS`, the ONE compiled value (120 s, Q6-signed 12-16; DS4's 120 s hold folded in),
  as a default a caller may override. `saguaro_return_after_give_total{family}` is the signal: a
  conversation back within 2 x `recent_s` of its VRAM giving way, with its bytes re-read, counts once -
  a rising count says the window is wrong. It rides `INFO return_after_give_qfn=<n>`, which the server's
  `/metrics` already folds into the engine's facts (verified against `serve/qfn_engine.py`'s INFO reader);
  no server change, no Monitor change. The engine keeps the count and says it on every count (the first
  counted return prints it; before that the key is absent - the engine's INFO-fact pattern).
- **D-002** (the fixed compiled order; cost only breaks ties; a test pins the order) - the order is the
  table's; `give_way_rank` reads it; `giveway_order_test` (runtime/mem) pins the table; this branch's
  test pins the engine's reads of it. The pick's cost-order is `t0` coldest-first, unchanged.

## The G3 resume arm the manager must look at (Q7)

Q7 (P3-BREAKDOWN, Ken's answer 12-16 in `ref/DECISIONS-ken-p3.md`): D-002/MEM-7 **reverses today's give
order** - today an admission empties the expert VRAM cache to floor 0 first (`slot_admit_fit`'s
`give_parallel`) and only then drops idle slots; MEM-7 gives idle-conversation VRAM (rank 3) and the
expert RAM tier (rank 5) before the expert VRAM cache (rank 7). Agents idle past `recent_s` will restore
from RAM where today they keep VRAM. Ken: implement as signed; **the G3 "resume" and
"lone-chat-after-a-neighbour" arms decide**, plus `saguaro_return_after_give_total`; a resume TTFT
regression beyond noise goes to Ken with the numbers - "not a reason to change the order silently."

What this branch owes that arm, and what it does not:

- **This branch does not reverse the order.** Behaviour is kept: the three paths keep today's order and
  today's picks (the rank split is computed and tested, but no pick consults it yet - see Notes 2). The
  reversal is p3-grow-path's: `slot_admit_fit` / `slot_grow_or_end` call `ClaimBook` + `Broker::grow`
  over the evictables, and the Broker walks `kGiveWayOrder` - ranks 3/6 among them through this
  adapter's `IdleVram`/`SavedRamCopies`.
- **The arm's measurement is here**: `return_after_give_qfn` on the engine's `/metrics` (the counter
  above). When p3-grow-path flips the order, the arm reads the counter beside the resume TTFT: a count
  climbing while agents idle past 120 s come back is the window (or the order) being wrong - the numbers
  go to Ken, per Q7.
- **The arm itself is a GPU card test** (this job's acceptance criterion, "CB1 G3 resume arm",
  P3-BREAKDOWN's job table): the manager runs it on the card with the engine built from this branch -
  see "GPU owed" below.

## GPU owed to the manager

1. **The engine builds with the wiring**: CUDA and HIP gfx906 (`engines/qfn`, the `strata` target now
   compiles `evict_conversations.cpp` and crosses to the top tree's `include/`), and the Mac Metal build
   (`metal/CMakeLists.txt` - the same two lines; unverifiable here, macOS only). The CPU-side evidence:
   the full-translation-unit `-fsyntax-only` (rc 0) and the GPU-off CMake configure (rc 0).
2. **The G3 resume arm + lone-chat-after-a-neighbour arm** (Q7, above) with the counter - the job's
   acceptance criterion.
3. **A serve run with `--batch`** to see the counter live: `INFO return_after_give_qfn=<n>` after a
   give-way + return within 2 x 120 s (the give lines and `BIDLE`s are unchanged, so the existing serve
   expectations hold).

## Notes and deviations

1. **The cache-eviction path does not note the counter.** MEM-7's counter measures conversations that
   return "after their VRAM gave way"; `ram_reclaim`'s last customer (the RAM conversation cache dropping
   its oldest) gives RAM, not VRAM - its returns count only when the conversation gave way through one of
   the slot paths first. The alternative (keying it by guessing which entry `evict_oldest` will drop)
   would mis-key whenever a paused entry sits ahead - a miss, not a false positive, but a systematic one.
2. **The rank split is not consumed by any pick yet** - behaviour kept, per the plan. Coldest-`t0`-first
   and the rank order coincide wherever `t0` and the turn-end stamp agree (the usual case: a slot's turn
   ends moments after its request started); where they diverge (a long request that ended recently vs a
   short one that ended long ago) the two orders can differ - that divergence is exactly what the counter
   measures, and the Broker's rank walk (p3-grow-path) is where the table's order becomes the pick's.
3. **`eidle_tick`'s timing is not rewired.** `SAGUARO_ELASTIC_IDLE_S` still drives the elastic-idle
   parks (the plan: "stays read"); the note for the P6 names CSV is at the read site (`:340`) and here.
   The timer's parks go through `park_body`, which is not one of the three lambdas - its gives are not
   counted either (same reasoning as Notes 1: the counter measures the three reclamation paths' VRAM
   gives; wiring the timer's park into the counter would widen the plan's scope).
4. **The counter's key matching is token-based and best-effort** (D-027 asks for a signal, not an
   audit): a give keys the slot's tokens at give time; a return keys the restored conversation's tokens.
   A conversation restored at a checkpoint shallower than its save, or re-saved deeper between give and
   return, misses (a miss, never a false positive - `note_return` counts only a pending give). The
   common path matches: the give's `persist_slot`/`slot_drop_save` saves exactly the tokens the restore
   later reports.
5. **The Prometheus series `saguaro_return_after_give_total{family}`** needs an explicit row in
   `serve/server.py`'s `prometheus()` when the manager wants it (that function carries only explicit
   rows; the precedent is `saguaro_ram_pressure_stage`). Until then the count is on `/metrics`' engine
   section as `return_after_give_qfn` (the INFO fold) - which is what the plan specified ("an INFO line
   the server's /metrics already turns into a counter; no Monitor change").
6. **The pin module ran** (Notes: the plan's "Run ONLY" names three; `tools/test_gen_tuning_table.py`
   ran because this branch changed its allowlist - verification of the change itself, one module, on its
   own). No test weakened: the widening adds exactly the engine's one header to the allowlist; every
   other offender still fails the pin.
7. **`scratch/build-cpu`** (the GPU-off configure, ~fetched llama.cpp/ggml) is left in the gitignored
   `scratch/` for the manager's reference; nothing in it is tracked.

Rules checked: MEM-7 ranks (1)/(3)/(6) + the write rule + one-log-line-per-give + the counter; LIFE-10;
LIFE-11; PERS-1; D-027; D-002; OBS-1 (no new page text); Q6 (recent_s = 120 s signed); Q7/Q19 (above).

No GPU, no engine run, no nvidia-smi; relative paths only (the one absolute path is the CUDA toolkit's
header dir for the syntax check); worktree-contained; `scratch/` for the build and logs; no sub-agents;
no questions asked (unattended); no `cd ..`, no `git stash`, no `pkill -f`; named-path commits
(`ef29c4d20f`, `07adcd11ab`, this report force-added past the shared exclude), never `git add -A`; no
attribution lines; the plan's test modules run one at a time.