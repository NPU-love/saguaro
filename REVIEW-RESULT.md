# REVIEW-RESULT.md - review of root-ckpt-batch (PLAN-root-ckpt-batch.md / REPORT-root-ckpt-batch.md)

**Verdict: MERGE-WITH-NITS**

Reviewed `git diff 2b171077577723fbc28b433e56eef9bb8546aaaa..HEAD` (base 2b17107757 = Saguaro 1.3.11-rc1;
HEAD fd7fa79016; six files, +503/-21) against PLAN-root-ckpt-batch.md and REPORT-root-ckpt-batch.md, every
claim re-verified first-hand against the tree. The fix is sound: the solo path's root save is ported to the
batch admission through one shared pure helper, both batch read paths save it and the slot keeps it, the
retention pin names the same position, the solo path's refactor is semantically identical, and the three
plan-named CPU test modules re-run green at HEAD (built fresh by this reviewer under scratch/review/). No
correctness bug found; no required plan item missing or deferred; the one deviation (the report committed
where the plan's last line says untracked) is disclosed and follows the int-1311b precedent the manager
accepted (REVIEW-RESULT at 4cc4fce4e6), so per the brief it is not a missing/deferred item and not
FIX-FIRST. Nits and observations below; the GPU card check stays with the manager.

## Plan conformance (binding)

The plan names no numbered items and no PLAN-UPDATE / RCA; the required items, each done (commit) or noted:

1. **Port the solo path's root save as-is to the batch admission's prompt read** - DONE, 6b5eacd60a.
   `root_scan` (engines/qfn/include/strata/program/root_boundary.hpp:88-98) is the solo inline scan as one
   function; `adm_prepare` computes `root_at` for a read from token 0 below the turn cut with the same switch
   and floor (engines/qfn/src/program/generate.cpp:22135-22141); path A saves it before the message block
   (:22509-22539), the stop paths carry it (:21441, :21481, four callers all pass it: :21530, :22230,
   :22683, :23542), completion pushes it into the slot's checks (:22761); path B ends pieces at `root_at`
   (:23479, :23717, :23753), saves each stage's part via `on_stage_chunk` (:23360-23379), assembles and
   pushes it in `finish()` (:23592-23600, :23626), with the cy_on first-feed init (:23885-23886). The solo
   path's inline lines became the helper call (generate.cpp:28153-28156).
2. **Same switch (SAGUARO_CACHE_ROOT_RUN, on by default)** - DONE. All three readers are the identical
   `getenv` lambda (generate.cpp:14492-14495 retention, :22135-22138 admission, :28145-28148 solo).
3. **Same leading_run_end walk** - DONE: `root_scan` calls `leading_run_end` unchanged; root_boundary_test
   (17 checks, re-run OK) confirms the helper did not move it.
4. **Same retention pin - the root this saves is the root retention pins** - DONE. `root_length`
   (conv_cache.hpp:102-115) reads the same switch; for an admission from 0 the search bounds coincide
   (`turn_at` is the prompt's last boundary, so `root_scan`'s `last_turn` bound and `root_length`'s
   `n_ids` bound scan the same boundaries, and a boundary always follows the root), and the test pins
   `root_length == root_scan` on three shapes (root_batch_test.cpp:101-102, :175-176, :194-195).
5. **Do NOT lower min_prefix** - DONE. message_boundary.hpp untouched (8,192 default); the test pins the
   10K row's message-boundary position (root_batch_test.cpp:164-177).
6. **One shared helper if the two call sites need the same lines** - DONE: `root_scan`, used by both call
   sites (generate.cpp:22140-22141, :28155-28156).
7. **Test: batch admission with a 6.3K system prompt and three tools saves a checkpoint at leading_run_end**
   - DONE, 2eeb1a8ad4 (root_batch_test.cpp:89-102; re-run: 20 checks OK, rc 0).
8. **Test: a second chat with the same system prompt + another question reuses it (the admission line's
   "M reused" = the root length)** - DONE (root_batch_test.cpp:109-144: `admit_reuse::pick` continues from
   the root, `tokens == 6300`; today's chain reuses 0 - the reported regression pinned). The admission line
   prints `j.resume` (generate.cpp:16740-16743 via :22770), which is pick's figure.
9. **Test: ROOT_RUN=0 keeps today's behaviour** - DONE for the plan's named shape (root_batch_test.cpp:146-149:
   the 6.3K chat saves nothing, the first boundary 600 under the 2,048 floor). Past the floor the switch keeps
   its solo semantics (=0 the first boundary, :150-162) - disclosed by the coder and consistent with the
   plan's binding "port as-is, same switch" line; see N2 for the CHANGELOG wording this leaves slightly
   broader than the behaviour.
10. **Test: a >8192 prompt still gets its message-boundary checkpoint** - DONE (root_batch_test.cpp:164-196:
    the 10K row's boundary unchanged, root and message boundary now the same position; a returning
    conversation names root 8,300 and message 8,450 apart, root first).
11. **Existing conv-cache / root_boundary tests** - RE-RUN at HEAD: root_boundary_test 17 OK rc 0,
    conv_cache_test PASS rc 0 (sources untouched by the diff).
12. **CHANGELOG bullet in 1.3.11** - DONE, 236db76e5e (CHANGELOG.md:159-177, appended after the peer-device
    bullet, house order).
13. **Card check (manager, later): the reporter's three-new-chats run** - OWED TO THE MANAGER by the plan's
    own wording ("manager, later"); listed in REPORT-root-ckpt-batch.md:84-88 and re-listed below.
14. **REPORT-root-ckpt-batch.md untracked** - the report is COMMITTED (fd7fa79016). Disclosed deviation
    (REPORT-root-ckpt-batch.md:104-109): the plan's last line vs the task instruction that says to commit;
    the instruction wins, the same course as int-1311b's report deviation whose review-and-acceptance is
    recorded at 4cc4fce4e6. Not a missing or deferred item, so not FIX-FIRST per the brief's own terms.
15. **Evidence ref/issue-26.md verified in the code** - DONE: ref/issue-26.md is in the tree and matches the
    code's reading (the base's root save is solo-path-only, the batch floor is 8,192, the batch turn cut lands
    after the question - all re-verified in the diff and at generate.cpp:22119-22127, :28277).

No test was changed from "answered" to "refused/fails" and no assertion weakened: the diff adds one new test
file plus its CMake target (engines/qfn/CMakeLists.txt:1983-1987); root_boundary_test.cpp, conv_cache_test.cpp
and message_boundary.hpp / slot_grid.hpp are untouched by the diff.

## Findings by severity

### FIX-FIRST

None.

### Nits

- **N1 - `root_at` missing from the two grid/checkpoint dedup spots that name the other cuts**
  (engines/qfn/src/program/generate.cpp:21266 and :22311). `align_grid`'s cut set is `{msg_at, turn_at}`
  (:21266) and path A's grid-save skip is `done == j.msg_at || done == j.turn_at` (:22311), while the
  `grid_at` construction does exclude `root_at` (:22159) - the exclusion was added, the two dedup spots were
  not. Consequence (only with a non-default grid knob, SAGUARO_SLOT_GRID >= 2 or SAGUARO_CKPT_SPREAD, since
  the default-off grid leaves `grid_at` empty and the callback unregistered, :22150, :22306): a grid
  position can snap exactly onto `root_at`, or a chunk end can land on `root_at` with an unreached grid
  position below it, saving a duplicate checkpoint at the same position - retention's `root_index` then pins
  the grid twin and the root itself sits unpinned. Both checkpoints are identical valid prefixes, reuse and
  correctness are unaffected, and the cost is one extra GDN state; it needs `root_at` at or past the grid
  spacing (default `--prompt-cache-every` 16384, generate.cpp:1058), i.e. a system prompt of ~16K+ tokens.
  Suggested one-liner for a follow-up: add `|| done == j.root_at` to the :22311 skip and `root_at` to the
  :21266 cut list. Not blocking.
- **N2 - the CHANGELOG's "today's batch path unchanged" clause is broader than the behaviour**
  (CHANGELOG.md:171-174). With `SAGUARO_CACHE_ROOT_RUN=0` the batch path now saves a first-boundary root
  wherever that boundary is at or past the 2,048 floor - a save 1.3.11-rc1's batch path never made - so
  "unchanged" holds for the reporter's 6.3K shape (the first boundary is under the floor), not for every
  prompt. The behaviour itself follows the plan's binding "port as-is, same switch" line (the solo path's
  =0 has always been the first-boundary scan, never "no root"), the test pins it deliberately
  (root_batch_test.cpp:150-162) and the report discloses it; only the CHANGELOG sentence over-reads.

### Observations (no action owed by the coder)

- **O1 - the CPU tests cover the position arithmetic, not the engine wiring.** root_batch_test drives the
  real pure functions (`admit_turn_cut`, `message_checkpoint_boundary`, `root_scan`, `root_length`,
  `root_index`, `admit_reuse::pick`) over the reporter's shapes, replicating `adm_prepare`'s call sequence -
  it cannot call `adm_prepare` itself (a lambda inside the CUDA-bound generate.cpp). The save/keep/finish
  wiring (path A :22509-22539, path B :23360-23379/:23592-23626, the four stop paths) is exercised only by
  the coder's `g++ -fsyntax-only` pass over generate.cpp (REPORT-root-ckpt-batch.md:77-80), which this
  reviewer did NOT re-run: it needs the CUDA toolkit headers, which live outside the worktree. The plan's
  CPU-test list is met; the wiring falls to the manager's card check.
- **O2 - settle-off still drops the root across continuations on one slot** (the report's open question 2,
  REPORT-root-ckpt-batch.md:89-96). Pre-existing rule (`slot_grid_settle_off`, slot_grid.hpp:94-105: with
  both grid knobs off a settle keeps the fresh checkpoints plus the single deepest old candidate); the plan
  does not ask for a settle change and the coder left `slot_grid_settle` untouched. Verified the reporter's
  scenario is unaffected: across three NEW chats the root survives every settle (a new chat's settle keeps
  the deepest old candidate, which is the root - generate.cpp:21384-21430, :22735; the interleaved
  continuation case is the report's single-slot arm). The manager should accept the rule or decide the
  follow-up.
- **O3 - the report cites a path outside the worktree** (`/data/llm/maya/.git/info/exclude:1637`,
  REPORT-root-ckpt-batch.md:109). Not verifiable from this worktree (the git dir is outside it); the same
  disclosure pattern was reviewed and accepted in int-1311b. No code path in the diff touches anything
  outside the repo, and no secrets appear in the diff.
- **O4 - the 10K row's checkpoint changes kind** (the report's open question 3, REPORT-root-ckpt-batch.md:97-101).
  Verified: at the coinciding position the batch read saves it as the root (the message block's `msg_at >
  j.at` is false after the root run, generate.cpp:22540), where 1.3.11-rc1 saved it as a tail-evictable
  message checkpoint (`msg_tail`, :22548) - matching the solo path's cuts rule (generate.cpp:28277,
  :28682-28683: the tail kind yields to the root). Reuse unchanged, eviction improves. Disclosed, correct.

## Checks performed (brief's list)

- **Correctness**: the solo refactor is semantically identical in every case (the helper's gates
  `turn_token < 0 || min_root <= 0 || last_turn <= 0` reproduce the old inline gates exactly, including the
  `last_turn <= 0` and `last_turn == 1` edges - root_boundary.hpp:90-97 vs the removed lines at the base's
  generate.cpp ~27762-27775). The batch gates mirror the solo ones (`j.resume == 0` is the batch counterpart
  of `read_from == 0 || resumed_from0`; `j.turn_at > 0` implies `j.r.ckpt` and `prompt_cache > 0`). A pause
  can never skip a cut's save: `stop_at_chunk` fires only at `c0 > 0` and strictly before the run's end
  (prefill.cpp:3693-3702), so `stopped_at_` is always below the cut and the resumed read re-enters the
  `root_at > j.at` block - the same guarantee the pre-existing msg/turn blocks rest on. The save order
  (root, message, turn, ascending) and the pool give-back on every stop path mirror the message/turn pattern
  line for line.
- **Feature OFF**: with the switch on (default) the batch path gains the save - that is the feature. With
  `SAGUARO_CACHE_ROOT_RUN=0`, the reporter's shape saves nothing (test-pinned); past the floor the batch path
  gains a first-boundary root - disclosed, see N2. The solo path, the 8,192 floor, `slot_grid_settle`, the
  fast lane (`fl_take` saves no checkpoints - nothing to port, verified: the diff touches no lane code) and
  every other path are unchanged.
- **Locks / threads / stdout**: no new locks or threads. The root saves take `ConvSyncScope` over the slot's
  writers exactly like the message/turn saves (generate.cpp:22517, :23368-23369); path B's per-stage
  callbacks write distinct `rparts[k]` / `rpart_ok[k]` elements (no data race, mirroring `mparts`), and the
  `jp` raw pointer is valid for the piece's life (inflight reaches 0 before `finish`/erase). `root_at` is
  written in `adm_prepare` before the job is published (the `set_up` release store, generate.cpp:23307) -
  same happens-before as `turn_at`/`msg_at`. New output is stderr-only (the two `fprintf(stderr, ...)` skip
  lines, :22530-22531, :23373-23374); no new stdout lines, the BRA lines are untouched - no interleaving
  change.
- **Generated file**: `serve/` and `tools/saguaro/` are untouched by the diff; `serve/qfn_engine.py` is
  byte-identical to the base, and the generator (`tools/saguaro/extract_qfn_engine.py`) is absent from this
  tree (the DIVERGENCE note from int-1311b: the generator was deleted, the file is the source) - the rule is
  moot, as in the two prior reviews.
- **Tests really exercise the change**: see O1 - the pure functions yes, the engine wiring no (CPU ceiling;
  the card check owes it). Re-ran the three plan-named modules one at a time, fresh builds, CPU only, no GPU
  anywhere: `root_batch_test` 20 OK rc 0, `root_boundary_test` 17 OK rc 0, `conv_cache_test` PASS rc 0 -
  all match the report's numbers. Logs under scratch/review/.
- **No paths outside the repo, no secrets**: in the code - none (relative includes only). In the report -
  O3.

## GPU work left to the manager (none run here)

1. The reporter's three-new-chats run (6.3K system prompt + 3 tools) at `--parallel 8` and `--parallel 1`:
   chats 2/3 should show "N reused" ~= the system prompt's length where they showed 0; the 10K row's ~9,980
   reuse kept.
2. The speed arm: `SAGUARO_CACHE_ROOT_RUN` off must be byte-identical to 1.3.11-rc1's batch behaviour on the
   6.3K prompt (it saves nothing there); on, the saved re-read shows in chats 2/3's TTFT.
3. The single-slot arm for the settle-off continuation drop (O2 / the report's open question 2) - confirm the
   manager accepts the pre-existing rule or schedules the follow-up.
4. Optionally re-run the coder's `generate.cpp -fsyntax-only` pass with the CUDA 13.1 headers (O1 - the one
   verification this reviewer could not repeat inside the worktree).

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md and tools/review_lint.py absent from the worktree).

---

Reviewer compliance: REVIEW-RESULT.md the only file written; no code edited; the three plan-named test
modules run one at a time, CPU only (no GPU binary, no engine, no nvidia-smi; the CUDA toolkit was not even
used - the syntax-check re-run was declined as out-of-worktree); relative paths only; no `cd`, no `git
stash`, no `pkill -f`/`pgrep -f`; no sub-agents; no questions asked; scratch only under scratch/ (fresh test
builds under scratch/review/); `git add` named the one file (never `-A`); no Co-Authored-By / Claude-Session
/ Assisted-by lines. The file is excluded by the shared info/exclude (the house pattern), so it is committed
force-added, as the prior review commits were.