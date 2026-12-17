VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT - p3-evict-conversations: idle conversations (ranks 3/6) and saved RAM copies (rank 1) as Evictables

Read-only review of `git diff bcd95ddcbc54fccfb97f88c226f8a827bbb9d2b7..HEAD` (3 commits: the adapter
`ef29c4d20f`, the wiring `07adcd11ab`, the report `5f92bc9aa7`) against PLAN-p3-evict-conversations.md
and REPORT-p3-evict-conversations.md. No blocking finding: every plan item is done with a commit, the
picks are the same picks as before (the delegation through `vram_park_pick` verified rule by rule), the
behaviour is kept (the two observable additions are the disclosed counter INFO line and the disclosed
rank-(1) clause on one diagnostic stderr line), no new locks and no new cross-thread access,
`serve/qfn_engine.py` and the generated tuning header untouched, no test weakened (the pin's allowlist
widening is Q19's own scheduled update, said in its commit), no paths outside the repo, no secrets.
Seven nits, all comment/cosmetic or theoretical; none changes behaviour. The plan's three test modules
re-run here CPU-only, one at a time, on a fresh GPU-off configure: 96 + 76 + 25 checks, all pass.

## Findings

### Blocking (FIX-FIRST triggers) - none

- No required plan item is skipped or postponed (Plan conformance below, all done with commits). The
  plan names no PLAN-UPDATE or RCA as binding (its references are SPEC/ARCH/DECISIONS/P3-BREAKDOWN;
  q1-rc3-fixes appears only as history inside comments).
- No test changed from "answered" to "refused/fails" and no assertion weakened: the only test-file
  change is the tuning-table inertness pin's allowlist (tools/test_gen_tuning_table.py:233, :252-254),
  which P3-BREAKDOWN Q19 itself schedules ("the first job that includes it ... updates the pin's
  allowlist ... in a commit that says so. It is not a weakened test"): the widening adds exactly one
  file (engines/qfn/src/program/evict_conversations.hpp - the engine's one header that names the
  table), the assertion stays `assertEqual(offenders, set())` for everything else, every other
  offender still fails, and the commit says so. evict_conversations_test.cpp is purely additive (new
  file, no `-` lines in the diff).
- The G3 order reversal (Q7) is not this job's: P3-BREAKDOWN's job table puts the `ClaimBook` +
  `Broker::grow` walk that reverses the order in p3-grow-path (ref/P3-BREAKDOWN.md:89), and this plan
  keeps behaviour until then (PLAN item 2). The report's "The G3 resume arm the manager must look at
  (Q7)" section is present and accurate (REPORT:152-175): the arm is a GPU card test (the job's CB1
  acceptance criterion) and is listed under "GPU owed to the manager".

### Nits (no behaviour change; fix when convenient)

- N1 engines/qfn/src/program/evict_conversations.hpp:98-99: "the coldest candidate is the oldest
  one's, so coldest-first already walks rank 3 before rank 6" is false where `t0` and the turn-end
  stamp diverge - the test's own mixed case (evict_conversations_test.cpp:87-96) picks the Recent
  candidate (slot 0, t0 10) before the two Old ones. generate.cpp:24601-24606 hedges it correctly
  ("wherever t0 and the turn-end stamp agree") and REPORT Notes 2 states the truth; the header
  comment should carry the same hedge.
- N2 evict_conversations_test.cpp:87: the comment "coldest first == rank 3 before rank 6" contradicts
  its own example (the pick returns the Recent slot 0). The assertion itself is right (the pick keeps
  `vram_park_pick`'s coldest-`t0` rule, D-002); reword the comment.
- N3 engines/qfn/src/program/evict_conversations.hpp, evict_conversations.cpp,
  evict_conversations_test.cpp: no trailing newline at EOF (the tree's neighbouring headers end with one).
- N4 generate.cpp:24564-24576: `clean_mib` is computed before `conversations.evict_oldest()` while
  the line's other figures are post-eviction - "holds %zu MiB clean" describes the pre-drop state. A
  diagnostic line nothing parses (checked: serve/, tools/, tests/, bench/ - no reader of
  "drops its oldest"/"still parked"); wording only.
- N5 engines/qfn/src/program/evict_conversations.cpp:18-31: `SavedRamCopies::pick` returns the serial
  as `long` - a serial above LONG_MAX would wrap negative and read as "-1: none clean". Theoretical
  (serials are small counters) and `pick` is not wired yet (only `releasable` is, generate.cpp:24570).
- N6 generate.cpp:24518: ram_reclaim's slot pick now compares `t0` as double seconds where the loop
  it replaces compared `time_point`s exactly - two `t0`s within ~1 ULP (~190 ns at this epoch) could
  tie-break by index instead of true age. vram_reclaim already used the double form (generate.cpp:
  24614, base code), the corner needs two near-simultaneous admissions both idle at the same pick,
  and either winner is a valid D-002 pick; behaviour-kept holds in every practical case.
- N7 tools/test_gen_tuning_table.py:217: the pin test's name `test_nothing_reads_the_header_yet` is
  now stale (the comment at :218-228 explains the scheduled update); a rename would keep the name honest.

## The checks the brief names

- **Correctness**: the adapter is pure and its reads are the compiled table's - `give_way_rank` over
  `saguaro::config::kGiveWayOrder` (evict_conversations.hpp:57-61; the table's ids/ranks 1/3/6 at
  include/saguaro/config/tuning_table_generated.hpp:96-102, `kRecentS = 120.0` at :76, Q6-signed).
  `idle_step`'s "more than recent_s" is strict (evict_conversations.hpp:86-89; tested at the edge,
  evict_conversations_test.cpp:41-45). The split reads `turn_end`, not `t0` (tested :57-60). The
  pick is `vram_park_pick`'s over the mapped fields (evict_conversations.hpp:101-109): the old
  ram_reclaim loop (exclude keep/admit_slot/busy-set, "big" holds, strict-smallest `t0`, earlier
  index on ties) and `vram_park_pick` with `AdmitGive::Never` (engines/qfn/include/strata/program/
  vram_park_pick.hpp:37-46) exclude and order identically - the same pick (N6's sub-ULP corner aside).
  vram_reclaim's pick is unchanged field-for-field plus the unused `turn_end` (generate.cpp:24607-
  24616 vs base). The gives are noted only after the park/drop succeeded (device-sync failure returns
  first: generate.cpp:18525-18526 before :18531, :24535-24536 before :24541, :24630-24631 before
  :24636); the return keys match
  the give keys on the common path (give: the dropped conversation's `sj.ids`; return: the saved/
  adopted conversation's own tokens - generate.cpp:21629 `from.live.ids`, :26409 `back_key` taken
  before the paused-branch can truncate `live`, :26492). `ReturnAfterGive`'s window/once-only/
  re-read/replacement/prune rules (evict_conversations.cpp:34-65) match MEM-7's "within 2 x recent_s"
  and are tested edge by edge (evict_conversations_test.cpp:157-216). `ConversationCache::Info`'s
  fields map positionally onto `RamCopyRec` (engines/qfn/include/strata/core/conversation_cache.hpp:
  432-438 vs evict_conversations.hpp:140-147). `park_policy.hpp`'s `Limits::keep_unsaved` is at the
  plan's cited line (engines/qfn/include/strata/core/park_policy.hpp:65).
- **Behaviour kept (the feature-OFF requirement - there is no flag; the plan's word is "behaviour
  kept")**: control flow is unchanged - `note_give` returns void, `note_return` gates only an INFO
  line and falls through (generate.cpp:21629-21633, :26492-26495); every give line, `BIDLE` line and
  return code is untouched. The two observable additions are the disclosed ones: the counter's INFO
  line (event-driven - only after a give plus a counted return) and the rank-(1) clause on the
  cache-eviction stderr line (generate.cpp:24571-24575; nothing parses it - checked). The write-first
  mechanisms are the pre-existing ones (`slot_drop_save` before the drop, generate.cpp:18518;
  `persist_slot` -> `park_body`, generate.cpp:20064; `sdir->flush()` before the cache eviction,
  generate.cpp:24556 - the line itself unchanged, a comment added). `SAGUARO_ELASTIC_IDLE_S` still
  read and still in charge of the elastic-idle parks (generate.cpp:339-347, read at :23878), noted
  for the P6 names CSV at its read site (:340-343).
- **Locks, threads, stdout interleaving**: no new locks anywhere in the diff (no mutex/lock_guard/
  atomic in either new file), so no nested-acquire question arises; `ReturnAfterGive`/`IdleVram` are
  lock-free and touched only from serve-thread sites (the six call sites above; the stdin thread
  touches only `StdinShared`, generate.cpp:15743+, the reader thread only runs the prompt read,
  :22346-22360 - neither reaches the new state, and the state sits beside the already-shared `bs`/
  `conversations`/`sdir` on the same paths). The new stdout line goes through `protocol_printf` - one
  `write(2)` per line, atomic however many threads emit (engines/qfn/include/strata/platform/
  protocol_out.hpp:87-125); the stderr clause rides an existing single `fprintf`. The server folds
  `INFO return_after_give_qfn=<n>` into its engine facts (serve/qfn_engine.py:1209-1212, :1423-1430;
  `_session_note` takes only `sess_json=`/`exit_save_s=`, :1552-1572, so the key is never swallowed)
  and `/metrics` spreads the engine's info (serve/server.py:6935+), no request ever sees the line -
  the report's "no server and no Monitor change" verified, and the Prometheus-series note is accurate
  (the explicit-row precedent `saguaro_ram_pressure_stage` at serve/server.py:7169).
- **Generated files**: `serve/qfn_engine.py` is not in the diff (0-line change); the generated tuning
  header (include/saguaro/config/tuning_table_generated.hpp) and its generator (tools/
  gen_tuning_table.py) are untouched - the pin's render test keeps header == generator. The branch's
  only generated-adjacent change is the pin test's allowlist, which Q19 schedules (above).
- **Tests that really exercise the change**: evict_conversations_test.cpp covers all four areas the
  plan names - the table's ranks read (test:26-33), the rank split at recent_s incl. the strict edge
  and a caller-supplied window (:35-63), write-before-drop/clean/releasable/pick (:115-146), never
  active or reading (:50-56, :83-86), the pick's parity with `vram_park_pick` (:65-96), the stamps
  (:98-112) and the counter's window/once-only/re-read/replacement/key-0/prune rules (:157-216). The
  wiring in generate.cpp is not unit-testable CPU-only (the TU needs the CUDA toolkit): the coder's
  `-fsyntax-only` rc 0 is disclosed (REPORT:107) and was NOT re-verified here (the toolkit headers
  are outside the worktree - containment); the wiring was reviewed line by line instead, and the
  manager's CUDA/HIP/Metal builds cover it (below). Re-run here: a fresh GPU-off configure of
  engines/qfn (rc 0), the three targets built clean, then each run one at a time -
  evict_conversations_test 96 checks OK, park_policy_test 76 checks passed, park_release_test 25
  checks passed (the report's counts, matching); evict_conversations.cpp clean under
  `-Wall -Wextra -Werror` re-verified. The pin module was not re-run (the plan's "Run ONLY" names the
  three above); the coder's 17-OK run of it is disclosed (REPORT Notes 6) and the change itself was
  verified statically here.
- **No paths outside the repo, no secrets**: every added line in the diff grepped for /data, /tmp,
  /opt, /home, password, secret, api_key, TODO/FIXME/HACK - clean. The new files take no environment
  and touch no device (the idle_reclaim/vram_park_pick pattern the plan asked for).
- **CMake**: the `strata` target on CUDA/HIP (engines/qfn/CMakeLists.txt:1272, :1281-1284) and Metal
  (engines/qfn/metal/CMakeLists.txt:149, :153-156) compile `evict_conversations.cpp` and take the top
  tree's `include/` for the compiled table; no header path exists in both include trees, so the
  crossing cannot shadow (checked by path comparison). The test target sits in the CPU block, not
  GPU-gated (engines/qfn/CMakeLists.txt:2323-2330). The Metal change is unverifiable here (macOS
  only) - owed to the manager below, as the report says.

## Plan conformance

The PLAN's numbered items, each with its commit (the plan names no PLAN-UPDATE / RCA as binding):

| # | PLAN item | Status |
|---|-----------|--------|
| 1 | New `engines/qfn/src/program/evict_conversations.{hpp,cpp}`: `SavedRamCopies` (rank `saved_ram_copies`; unsaved written first then counted, `Limits::keep_unsaved` park_policy.hpp:65), `IdleVram` with `idle_vram_old`/`idle_vram_recent` split at `config::kRecentS`, release parks the VRAM window through the park path (LIFE-10), never an active or reading slot; each records its turn-end time; `saguaro_return_after_give_total{family}` counts a return within 2 x recent_s with bytes re-read (INFO line, no Monitor change) | done (`ef29c4d20f`; adapter as specified, pure; the release stays the park path - `persist_slot` -> `park_body`, generate.cpp:20064; the counter rides `INFO return_after_give_qfn=<n>`, fold verified) |
| 2 | The three lambdas call these classes (behaviour kept until p3-grow-path hands them to the Broker); `SAGUARO_ELASTIC_IDLE_S` stays read, noted for the P6 names CSV as replaced | done (`07adcd11ab`; drop loop notes the give :18531, ram_reclaim picks through the class :24522 + notes :24541 + `SavedRamCopies::releasable` :24570, vram_reclaim picks through the class :24618 + notes :24636; the env var still read :23878, noted :340-343) |
| 3 | CPU tests: rank split at recent_s, write-before-drop, active/reading never released, the counter | done (`ef29c4d20f`; all four areas in evict_conversations_test.cpp, re-run here: 96 checks OK) |
| 4 | Run ONLY: the new tests + park_policy_test, park_release_test | done (coder: ctest 3/3; reviewer re-ran the three one at a time on a fresh GPU-off configure: 96/76/25, all pass; the coder's one extra run of the changed pin module is disclosed with its reason, REPORT Notes 6 - a changed test module verified, the shape the int-p3a review accepted) |
| 5 | REPORT-p3-evict-conversations.md with "Rules checked" (MEM-7 ranks 1/3/6, LIFE-10/11, PERS-1, D-027) + the G3 resume arm the manager must look at (Q7) | done (`5f92bc9aa7`; the report's "Rules checked" line names all of them, REPORT:224-225, and the Q7 section is at REPORT:152-175) |

No item was left undone by the coder; the deviations the report discloses (the pin module's extra run,
Notes 6; the cache-eviction path not noting the counter - a RAM give, not a VRAM one, Notes 1; the
rank split not consumed by any pick yet, Notes 2; the timer's parks not counted, Notes 3; the counter's
key matching best-effort, Notes 4; the Prometheus row when wanted, Notes 5) are all plan-consistent or
scope notes for p3-grow-path, none of them a required item skipped.

## Rules checked

Rules checked: MEM-7 (ranks (1)/(3)/(6) + the write rule + one-log-line-per-give + the counter), LIFE-10, LIFE-11, PERS-1, OBS-1 (ref/SPEC-saguaro.md); D-002, D-027 (ref/DECISIONS.md); Q6, Q7, Q19 (ref/P3-BREAKDOWN.md, ref/DECISIONS-ken-p3.md) - checked against the implementation at the lines cited above; the report's own rule claims (REPORT:114-150) all verified true, including LIFE-10's "never an active or reading slot" (the busy set, tested) and LIFE-11's write-first at every acting path.

## GPU owed to the manager (none run here)

1. The engine builds with the wiring: CUDA and HIP gfx906 (`strata` now compiles
   `evict_conversations.cpp` and crosses to the top tree's `include/`) and the Mac Metal build
   (engines/qfn/metal/CMakeLists.txt - unverifiable here, macOS only). The CPU-side evidence this
   review adds: the GPU-off configure rc 0, the three test targets built clean, and the full manual
   review of the wiring; the `generate.cpp` `-fsyntax-only` re-check was not run here (the CUDA
   toolkit headers are outside the worktree) - the manager's CUDA build covers it.
2. The G3 "resume" and "lone-chat-after-a-neighbour" arms (Q7, ref/DECISIONS-ken-p3.md:5) with the
   `return_after_give_qfn` counter beside the resume TTFT - the job's CB1 acceptance criterion; a
   resume TTFT regression beyond noise goes to Ken with the numbers, not a silent order change.
3. A serve run with `--batch` to see the counter live (`INFO return_after_give_qfn=<n>` after a
   give-way plus a return within 2 x 120 s; the give lines and `BIDLE`s are unchanged).

## Process

REVIEW-RESULT.md the only file written and committed (the house way - the previous review's commit
`bcd95ddcbc` is the same shape); no code edited; no GPU, no engine, no `nvidia-smi`; the plan's test
modules run one at a time; relative paths only; `scratch/build-cpu` (gitignored) for the configure,
build and runs; no sub-agents; no questions asked (unattended); no `cd ..`, no `git stash`, no
`pkill -f`; named-path commit, never `git add -A`; no attribution lines. tools/review_lint.py: OK.