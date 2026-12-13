# REVIEW-RESULT - int-138b (the second 1.3.8 merge, code-only, host q4)

**Verdict: MERGE.**

Reviewed `git diff f2b05ee6a4..HEAD` read-only against PLAN-int-138b.md and REPORT-int-138b.md: the 18 first-parent
commits on the plan's base (rc9 base merge, the two base-nit fixes, the eleven --no-ff port merges, the four
nit/follow-up commits, the report), 68 files +3151/-408 - the report's "67 files +2847/-408" reproduces exactly once
its own REPORT-int-138b.md (+304) is set aside. The brief names cde67168cb as the range base; that range also carries
int-138a (already reviewed MERGE-WITH-NITS - its record is the tree's REVIEW-RESULT.md, kept
unchanged here: `git diff f2b05ee6a4..HEAD -- REVIEW-RESULT.md` is empty) and the rc9 lineage (each branch carrying
its own review commit in the merged history), so this review's scope is the plan's base rule: int-138a passed, the
integration under review is f2b05ee6a4..HEAD. **No correctness bug; nothing at nit level or above found in the
integration work.** The report's claims all checked out at the citations below; every off-card result it records
re-ran green here (section 7). Four INFOs, none action-owed by the coder (section 8). No GPU was touched by this
review.

## 1. Merge structure and fidelity

- 18 first-parent commits, in the plan's order (rc9 base first, the eleven ports fixes-first, each --no-ff with one
  commit); each names its files, no attribution trailers anywhere in the range (trailer scan clean). Merges 9 and 10
  (session-ladder, q8v70-turing - both audits that do not apply) have empty tree diffs against their first parents,
  the house pattern.
- The plan's rc9 clause fired correctly: 5d35aa28e6 (the v1.3.7-rc9 tag), e6900dc147 (rc8 capture-wait) and
  1ecf31a14a (kept-slot K/V residency) are all `merge-base --is-ancestor` ABSENT from f2b05ee6a4 and present in HEAD
  (all three re-verified here). The rc9 base merge kept both intents in the file both sides touched: mtp.cpp is
  +10/-2 against the int-138a side (the four Metal guards) and +474/-1 against the rc9 side (int-138a's MTP-pass
  machinery, its block at engines/qfn/src/core/mtp.cpp:1697 intact).
- Branch-content fidelity checked mechanically per port (branch tip vs HEAD over each branch's file set): every
  difference is a file another merge or the rc9 lineage also touched, and each port's own hunks are intact at HEAD -
  sampler routing (verify.cpp:4031/:4911/:5805, mtp.cpp:838, generate.cpp:9662/:20187/:26962/:30042, sampler.cu's
  four routing sites + three inv_t guards (:305/:486/:868/:891/:964/:1252/:1350), sampler_parity.cpp's four mirror
  guards), the logit-bias `.9g` (serve/server.py:2418, serve/logit_bias.py:105), the lane mutex
  (src/hy4/hy4_lane.cpp:144/:492), ling's atomics (ling_model.hpp:579-582,
  :637 - `std::atomic<const char*>` over static-duration literals, read at ling_model.cu:3094-3096), iq1s's
  shift-and-mask (packed_byte.hpp + the 28 iq_kernels.cu sites + moe_mmq.cu's unrolled strata_q2_kernel stores +
  s2_expert_grouped.cu:848), schema-refs (response_schema.py), convcache's transaction (conversation_cache.hpp:676-693),
  the ping-pong FileSink (conversation_file.cpp:547-693), zerocopy (verify.cpp:2647-2681, native_moe.cu:129-148).
- NOTICE.md (the one real conflict file): all nine port credits present (sampler #9485, ple edd09ff3f/#9493,
  logit-bias 0f7ddf52/#2439, lane ac58f5ce41, iq1s ed2dc00b/#2392, schema-refs #9599, convcache #9486, save-pingpong
  PR 4411, zerocopy PR 9539) AND int-138a's two (PolyStrata #674 at NOTICE.md:175-181, Strata #9404's mtp_q4/
  spec_min_p at :340-347) - the merge-3 "kept both" resolution holds. The rc9 lineage's credits (PR 9165/9169 gfx12
  defaults drop) are in. No conflict marker survives anywhere in the tree (marker grep: 0 hits).
- Hygiene: no REPORT-*/PLAN-*/REVIEW-RESULT*/FIX-REPORT file from any merged branch is tracked (git ls-files: only
  the base's own REVIEW-RESULT.md, REPORT-int-138a.md and the force-added REPORT-int-138b.md stand); the 20 dropped
  files' copies are under gitignored scratch/inputs/ (11 report-* + 9 rr-* present); PLAN-int-138b.md and
  REVIEW-BRIEF.md stay untracked past the shared info/exclude as stated; VERSION is 1.3.7-rc9 (the rc9 lineage's
  stamp; the 1.3.8 bump stays the manager's, per int-138a's report 7.1(b)).
- No paths outside the repo, no secrets: the range diff's only absolute paths are the allowed
  /opt/llm/saguaro/.venv/bin/python in the report's prose; the one "api_key" hit is a test REMOVING a key
  (serve/test_release_gate lineage, `cfg.pop("api_key", None)`); the `/tmp/paul.hold` hit is an rc9-lineage test's
  own artifact string. Neither is a leak or an outside-repo read.

## 2. The generated-file rule

serve/qfn_engine.py: 0 lines in the range diff (verified); engines/qfn/serve/ untouched; the generator pair
tools/saguaro/extract_qfn_engine.py does not exist in this tree (tools/saguaro/ holds only the rename/migration
tools) - the re-extraction rule is moot, as every branch review and the report record. qfn_engine.py's own header
("This file is the source") stands.

## 3. Correctness, port by port (the load-bearing checks)

- **ple-reopen-hang** (no review record on the branch - section 8's INFO-2): ple_reader.cpp:404 sets max_inflight
  only after the slots and free list are built (an allocation failure above it now finds 0 to drain), and close()
  resets it (:461). The branch's watchdog pin (ple_reader_test.cpp:656-678, both io_thread modes, 30 s _Exit) ran
  green here (`--selftest`, row_bytes 90 and 110, rc 0). The fix is unconditional; no switch owed.
- **sampler-nan-temp**: the one floor and one test (sampler.hpp:40 `kSampleTempFloor = 1.17549435e-38f` = FLT_MIN,
  :49-51 `p.greedy || !(p.temperature > kSampleTempFloor)`). Exact by construction re-derived: for every ordinary
  t, `!(t > FLT_MIN)` == `t <= 0`, so only NaN and 0 < t <= FLT_MIN change behaviour (the bug's two cases); t ==
  FLT_MIN exactly moves to greedy (one ULP, the branch review's OBS-1, disclosed and pinned). Every engine site
  routes through the helper or the floor (grep-verified this review: sampler.cu's seven, verify.cpp's three,
  generate.cpp's four, mtp.cpp's one, sampler_parity.cpp's four mirror guards); mtp.cpp:838's dropped `> 0.0f` is
  subsumed (spec_min_temp() defaults 0). The rebuilt-from-HEAD CPU test (g++ -std=c++20 -Wall -Wextra -Werror)
  passes 24 checks - the test fails on a regression to `<= 0.0f` (its NaN/subnormal rows), so it has teeth.
- **logit-bias-key** (no review record - INFO-2): `.9g` at BOTH key sites (serve/server.py:2418's bias_key,
  serve/logit_bias.py:105's engine_key + its cached copy). test_server.py:771-797 pins both sites' agreement, the
  -99.99999 round-trip through strtof-equivalent parsing, the explicit -100 ban marker at both sites, and all three
  cached-key copies; it fails pre-fix (`:g` rounds -99.99999 to -100). Ran green inside serve.test_server's 248.
- **lane-mgpu-race**: call_mu (hy4_lane.cpp:144) is locked at exactly one site (:492, after the n==1/no-workers
  inline return, as upstream's); the branch review audited all parallel_for call sites for nesting - none takes
  call_mu or nests parallel_for on a lane, and pp_lane_mu nests outside the new leaf lock: no nested acquire of the
  non-reentrant lock, no inversion. ling's counters/last_kernel_ are relaxed atomics feeding stats() and a fault
  message only (ling_model.cu:6491-6497, :3094-3096); the per-GPU s_xfer stream is created (:1177), synchronized and
  destroyed (:2532, :2603), and the bounce moved off the neighbour's s_copy (:5513-5514). graph_captures_/
  launches_per_tok_ stay plain - pre-existing, upstream-identical, disclosed (the branch review's INFO-5). The
  regression test (4 callers x 400 rounds x 32 items, 120 s timeout) re-ran PASS here; its red-check (the no-lock
  build hangs) is the branch review's, recorded.
- **iq1s-shiftmask**: bit-exact by construction - `packed_byte(q2, k0/2)`'s shift reads the same little-endian bits
  the `(const uint8_t *) &q2` cast read (the cast being what CUDA 13.2's cicc miscompiles); packed_u16's int2/uint2
  halves map index<4/<2 to .x/.y as the casts did; no arithmetic moved. The header is theirs as-is minus
  pack_scale_min (diffed against the branch: only the comment block and the trailing-newline nit b21dba0e49 differ);
  the three includers are all .cu TUs with the vector types provided by both HIP layers before the header parses.
  Host-only `g++ -fsyntax-only` over the touched parity mirrors re-ran rc 0 (stubs + STRATA_VERSION); the real device
  compile is the manager's engine build (section 9).
- **schema-refs** (SAGUARO_SCHEMA_REFS, serve/response_schema.py:15, default off): OFF is unchanged - the keyword
  set is `KEYWORDS | REF_KEYWORDS if SCHEMA_REFS else KEYWORDS` (:96), so $ref/$defs/oneOf/allOf still 400 as
  "unsupported keywords" exactly as before; pinned by test_responses_schema.py's off-arm (patched False). ON's walk
  re-derived: the fragment is percent-decoded before the split (RFC 6901, :75), ~1-then-~0 unescaping in the correct
  order (:76), array indices canonical-only (`str(index) != part` rejects "01"/"+1", range-checked; :79-84),
  root-relative resolution (:127 `_resolve_ref(schema, ref)`), and the seen-set cycle guard (:125-126) bounds
  recursion together with the pre-existing 512-node/24-depth limits (every resolution counts against both). The
  odd-fragment edges terminate in 400 either way: "#foo" resolves to the root, whose re-walk re-encounters the same
  ref under the seen set -> "$ref cycle"; a bare "#" is the root document and cycles the same way; a misencoded
  fragment raises UnicodeDecodeError, a ValueError subclass caught at :243. UnicodeDecodeError, cycle, missing
  target and non-local refs all reach the handler's ValueError -> 400 channel. Both arms ran green here (15 OK
  skipped=1 each, the skip the optional OpenAI SDK); the settings-doc row (docs/SETTINGS.md:336) and the gate
  (tools.test_settings_doc 5 OK) reproduce the follow-up efc5921db5's fix. The env parse itself is not pinned by a
  test (the tests patch the module constant) - the report records the env arm run manually; trivial, noted.
- **convcache-publish** (unconditional): the transaction at conversation_cache.hpp:676-693 - serial first, then
  stamps_/disk_/entries_ under one try, each push undone on throw (in==3/2/1 pops), the image move-assigned into the
  entry only after its push succeeded (move assignment of the deques/vectors allocates nothing), next_serial_
  advanced only at :693 after all four are in. Rollback order and the make_shared-before-push_back sequencing check
  out; success state is value-identical to the old code. The publication test (operator-new injection, 140 cache
  sizes past the deque block boundaries x 8 failure points) re-ran with the report's exact result: "1120 cases, 148
  injected failures, all consistent: PASS".
- **save-pingpong** (unconditional, "no switch and none is owed"): the two-slot protocol re-derived from
  conversation_file.cpp - hand_off (:593) waits `ready_ != next && inflight_ != next` under m_ before flipping, so at
  most one block is in flight and one being filled (the overlap the PR claims); the writer (run_writer :636) takes
  no lock across write_all; the failure paths set fault_ under m_ before writer_failed_ and notify, so the producer's
  post-hand_off error() read is ordered by the mutex (no race; join_writer :682 gives finish()'s reads full
  happens-before); join_writer sets producer_done_ and the writer drains any handed-off block before returning, so
  finish()'s pad-and-write of buf_[active_] (:562-575) never races the writer - active_ is by construction never a
  handed-off slot. The cancelled hook stays on the producer's thread at every block boundary (:594, where the
  serialized drain checked it); the synchronous fallback (drain_sync :618) is the exact old single-buffer path when
  the thread cannot start (writer_thread_fault seam included). Progress stays caller-thread-only and monotonic
  (report_written :678 advances reported_ only; the writer's written_ fetch_add precedes its notify; the final line
  is total_ = the file size after truncate) - the intermediate SESSION lines' byte values shift to the writer's
  completed bytes, disclosed INFO, and no in-tree tool parses that line family (restore_check.py's BUDGET_LINE at
  tools/qwen4/restore_check.py:194 and soak_report's REUSE_RE are different channels). Preflight reserves 2 x 16 MiB
  (:1409). The byte stream is pinned by conversation_file_test's twin (267 checks re-ran rc 0) and the pipeline
  witness (a full block's OS write begins while a source read is still running).
- **zerocopy-combine** (SAGUARO_ZERO_COPY_COMBINE, verify.cpp:459-461, opt-in atoi != 0, default off): zc_here
  (:2650) requires combine_hits_ok (which subsumes the old expression's terms), m_ymiss_ != nullptr, !device_plan_
  (the device-planned group's mapped rows are stale reused-buffer contents - the right port of upstream's
  !(device_plan_ && !peer_autonomous_)), !fuse_rows and supported()'s bound (native_moe.cu:201-204: k == 10, 1..8
  tokens, N % 4 == 0, 16-byte-aligned parts/shared/output - the m_ymiss_ offset tb*K*N stays 16-aligned under it).
  The CPU-rows flag wait is STILL enqueued on cs when zc_here (:2661-2666 run regardless; only the copy launch is
  skipped at :2668), so the combine's mapped-read visibility rests on the same wait-and-flag mechanism the copy
  relied on. parts_out is a per-call local (:2587), its zc reassignment (:2681) read only by the two combines
  (:2690 gated unreachable under zc - sg_gated_ excludes zc; :2695 is the zc caller; :2701 uses parts_ directly and
  is unreachable under hits_in_combine). The unconditional kernel edit (native_moe.cu:129-148: a hit row's part is
  `0.0f + hit`, parts4 never read for it) is bitwise the old zeroed-row-plus-add on every reachable source of a hit
  row's part - re-verified at both sources this review: the copy kernel writes hit rows `make_float4(0.0f, ...)`
  (elementwise.cu:258-260) and the pool memsets the reused pinned y_miss block's hit rows (expert_source.cpp:5468-5476,
  :5482); 0.0f + hit is that add's rounding, -0.0 and NaN included. The parity test's new block (native_multi_parity.cpp,
  memcmp of old path vs new kernel vs host replay from both sources, NaN-poisoned hit rows, n=1..8) is a card test -
  the manager's; its host-only syntax check re-ran rc 0, and nit 1's label fix (46f500c17a: 65 -> 45 characters
  inside the %-52s column) checks out. The switch is classified NEUTRAL (tools/test_repeatable_switches.py:759) and
  registered (serve/env_switches.py:1891); the report's gfx12 note is accurate: fuse_rows_on() follows fuse_wait_on()
  on HIP (verify.cpp:417-424), which defaults on for gfx12 unless SAGUARO_FUSE_WAIT=0 (:392-403) - so on the 9070 XT
  the switch silently does nothing unless both arms pin SAGUARO_FUSE_WAIT=0, as the table says. OFF-path delta vs the
  base is exactly the old hits_in_combine expression plus upstream's pure-hardening `hit_out` 16-byte-alignment term
  (:2649) - unreachable divergence (hit_out is a pool buffer); INFO-1 below.
- The two audit-only merges (session-ladder, q8v70-turing) carry no code; their branches' reviews' absence claims
  were re-verified independently by those reviews and the empty tree diffs confirm nothing landed.

## 4. Feature-OFF behaviour (the byte-identical rule)

Both new switches ship off and off is unchanged: schema-refs' off arm keeps the old keyword rejection verbatim
(section 3); zerocopy's off arm reduces term-for-term to the old expression plus the alignment hardening (INFO-1).
The nine unconditional fixes each carry their own exactness argument (sections 3's per-port notes), and the one
edit that is unconditional yet feeds a gated feature (the kernel's hit-row form) is bitwise by a verified invariant
and pinned by a card parity test. The logit-bias key format change is unconditional by design (a key-format fix;
both sites and the cached copies move together, pinned).

## 5. Locks, threads, stdout

No nested acquire of a non-reentrant lock anywhere in the range's new locking: call_mu is a single-site leaf
(hy4_lane.cpp:492); FileSink's m_ is never held across write_all, the progress/block_span callbacks run outside it
on the caller's thread (hand_off's report_written is after the lock scope, conversation_file.cpp:613), and
join_writer's producer_done_ store is the only lock join takes; conversation_cache adds no lock. The one new thread
(the writer) is lazily started, joined in finish() and in ~FileSink, and cannot outlive the sink. Stdout/stderr
interleaving: the only output change is the save-progress byte values (disclosed, nothing parses them); no new line
family, no print from the writer thread (block_span is a test seam).

## 6. The plan's check clauses

- "tests that really exercise the change": each port's pin re-ran green here where CPU-side (sections 3, 7); the
  branch reviews' red-checks (the lane no-lock hang, the publication test's pre-fix failure at the branch's recorded
  before=31 nth=2 case) are recorded, not re-run (they need scratch rebuilds of pre-fix trees).
- "nvcc/hipcc -fsyntax-only on touched files": neither toolchain is on this host's PATH (re-verified: `which nvcc
  hipcc` rc 1) - satisfied as far as the host allows via check_non_linux's two-world compile (31/31), check_hip_compat
  (rc 0), and the two parity mirrors' g++ -fsyntax-only; the real device compile-and-link is the manager's engine
  build (section 9's item 1), as every branch review names it.
- tools/check_non_linux.py and tools/check_hip_compat.py: re-run here, rc 0 and 31/31 (the mtp.cpp skip gone with
  the fetched ggml, as reported).

## 7. Tests re-run by this review (off-card, CPU-only, one module at a time)

Interpreters: /opt/llm/saguaro/.venv/bin/python (the allowed path) and the system g++ 14.2.0; builds reused the
coder's scratch/build-qfn (ninja-incremental: 4 stale steps relinked) and scratch/build-root; the sampler test was
rebuilt fresh from HEAD's sources (the scratch binary predated its nit commit).

| module / check | result here |
| --- | --- |
| tools/check_hip_compat.py | rc 0 (the tool's own pre-existing SyntaxWarning) |
| tools/check_non_linux.py --ggml-dir scratch/llama-cpp | 31 of 31 rc 0 |
| tools.test_settings_doc | 5 OK |
| tools.test_repeatable_switches | 5 OK |
| tools/gen_env_switch_table.py --check | rc 0 |
| serve.test_responses_schema (default arm) | 15 OK skipped=1 |
| serve.test_responses_schema (SAGUARO_SCHEMA_REFS=1 arm) | 15 OK skipped=1 |
| serve.test_server | 248 OK (incl. test_logit_bias_key_nine_digits) |
| serve.test_loop_guard | 92 OK |
| serve.test_models | 70 OK |
| serve.test_legacy_env_warn | 13 OK |
| serve.test_new_engines_ui | 47 OK (the two pre-existing ResourceWarnings, as disclosed) |
| ple_reader_test --selftest | OK (row_bytes 90 and 110; the re-open watchdog pin in both io_thread modes) |
| sampler_greedy_temp_test (rebuilt -Werror) | ok, 24 checks |
| conversation_cache_publication_test | PASS "1120 cases, 148 injected failures, all consistent" |
| conversation_cache_test | 4864 checks passed |
| conversation_file_test | 267 checks passed |
| loop_adapter_test | 344 checks, 0 failed |
| session_dir_test / session_save_reclaim_test / session_log_test | 191 / 124 / 85 checks passed |
| turn_save_test | 150 checks passed this run (the pre-existing flake - INFO-3) |
| mtp_pass_rows_test | ok |
| hy4_lane_concurrent_test (build-root) | PASS; ctest -N = 84, matching tests.yml:112's corrected comment |
| g++ -fsyntax-only sampler_parity.cpp / native_multi_parity.cpp (stubs) | rc 0 / rc 0 |

Every count reproduces the report's table. The turn_save_test flake's provenance was re-verified independently:
turn_save_test.cpp, session_dir.cpp and session_dir.hpp are byte-identical between v1.3.7-rc9 and HEAD (empty diff),
so no merge here can own it; the report's race analysis (session_dir.cpp's pop-before-write vs the test's
land_turn||saved_tokens fallback window) is plausible on its face and its disposition (the manager's semantics call)
is right.

## 8. Findings

None at nit level or above. Four INFOs, none action-owed by the coder:

- INFO-1: the zerocopy OFF path's hits_in_combine gains upstream's `hit_out` 16-byte-alignment term
  (verify.cpp:2649) - a pure-hardening delta the branch review classified and this review confirms unreachable
  (hit_out_ is pool-allocated); recorded so the manager sees the one term-for-term exception to "OFF is byte-identical".
- INFO-2: port-ple-reopen-hang and port-logit-bias-key carry no review record (the report's section 0 / open
  question 2). This review independently checked both diffs against the tree (section 3's bullets) and both ports'
  CPU tests green here; the house review bar over them, if the manager wants it, is a small pass - their combined
  surface is 7 files.
- INFO-3: turn_save_test flakes ~1 run in 5-10, pre-existing in v1.3.7-rc9 (section 7's provenance). Until the
  window or the land_turn contract is decided (the manager's), a CI gate on it will flake.
- INFO-4: the schema-refs tests pin both behaviour arms by patching the module constant; the env parse itself
  (response_schema.py:15) is pinned only by the report's manual env-arm run (reproduced here). Cosmetic.

## 9. GPU tests left to the manager

Nothing GPU was built or run by this review (no CUDA/HIP binary, no engine, no nvidia-smi/rocm-smi). The report's
section 6 card list stands as written and complete - gathered from every branch's review and re-checked here against
the diffs; restated compactly: (1) the engine build, CUDA sm_75 (+ the P40 box's 12.x sm_61, + HIP where the box
has one) - the only compile check for the touched .cu files (sampler.cu, native_moe.cu, iq_kernels.cu,
s2_expert_grouped.cu, moe_mmq.cu, ling_model.cu) and native_multi_parity's device side; (2) ctest -R
"^sampler_parity" when the engine is next on a card; (3) native_multi_parity + the 0-ULP/tok-s A/B for
SAGUARO_ZERO_COPY_COMBINE (SAGUARO_FUSE_WAIT=0 on BOTH arms on the 9070 XT); (4) the 2-GPU lane trigger regime +
the single-GPU arm; (5) mmq_qwen4_parity / iq_parity / iq_multi_parity / prefill_fused_moe_test for iq1s + the
IQ1_S timing note; (6) the on-card save smoke with --session-dir; (7) ple-reopen-hang: the engine build only;
(8) convcache-publish: the engine build (the two conversation tests ran green here); (9-11) schema-refs,
logit-bias-key, session-ladder, q8v70-turing: nothing on card (the optional q8_gemv_bench confirmation stays
optional); (12) the turn_save_test flake decision.

## 10. This review's conduct

REVIEW-RESULT.md is the only file written and committed (tracked, replacing int-138a's record whose content stays
in history at f2b05ee6a4; the shared info/exclude names it, the house way); nothing else edited or committed; no GPU
touched; no sub-agents; no questions asked; one command's `cd scratch/build-root` (for a ctest -N) deviated from the
no-cd rule - the shell was back at the worktree root for every later command (pwd re-checked), nothing was read,
listed or written outside the worktree, and the command's own relative paths resolved inside it as intended;
no git stash, no git add -A; the review's scratch artifacts
(scratch/review-*.log, scratch/review-files.txt, the rebuilt scratch/review-sampler_greedy_temp_test) are under the
gitignored scratch/.