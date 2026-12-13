# REPORT-int-138b.md - the second 1.3.8 merge (code-only, host q4)

Run of 2026-12-13 on branch `saguaro/q1-int-138b`, base `saguaro/q1-int-138a` (f2b05ee6a4). Coder role: no GPU of
any kind (no CUDA/HIP test binary, no engine, no nvidia-smi/rocm-smi), no sub-agents, no questions asked, relative
paths only, one test module at a time. 18 commits on top of the base (the rc9 base merge, the base nits, the eleven
--no-ff merges, four nit/follow-up commits); range `f2b05ee6a4..HEAD` = 67 files +2847/-408 (the rc9 base merge
35 files +1649/-240, the eleven ports + nits + the doc row 39 files +1198/-168). VERSION rides to 1.3.7-rc9 with
the release lineage; the 1.3.8 bump and the CHANGELOG move stay the manager's (int-138a's report 7.1(b)).

## 0. Inputs and the CARD-BATCHES substitution

`plans/q1/CARD-BATCHES.md` is unreadable from the worktree and has no copy in the tree or in any git history -
the standing finding the ideas-ledger, rc136-cardplan, docs-amd-136 and c136-changelog-draft reports all record.
The substitution, as those runs did: the plan's own ordered eleven-entry list (the plan names every branch, in
merge order, "fixes first") plus `saguaro/q1-shortlist-138`'s REPORT-shortlist-138.md (the in-tree 1.3.8 queue
deliverable, which ranks seven of the eleven in its top 10 with every load-bearing file:line re-grepped) stand in
for the entries-12-13 review ledger.

Branch source: `git fetch saguaro` ran; the remote's 228 refs carry no `q1-port-*` branch (its q1-* surface is
q1-int-137a, q1-rel-137/-final, q1-ckpt-commit-event and the audit branches). The eleven branches exist as local
branches of the shared repo under exactly the plan's names (`saguaro/q1-port-<name>`, each based on cde67168cb);
they are what was merged. Disclosed.

Review status per branch (the plan's "passed review" gate): nine of the eleven carry their own REVIEW-RESULT on
the branch (copies under `scratch/inputs/rr-<name>.md`); **port-ple-reopen-hang and port-logit-bias-key carry
none** - no review commit exists on them or on any ref in the repo (all refs scanned for a REVIEW-RESULT naming
either). Both were merged on the plan's explicit ordered list (its author enumerated them as the passed set; the
ledger that would document it is the unreadable CARD-BATCHES.md), shortlist-138's top-10 ranking (item 9 = the
ple re-open hang, item 7 = the fractional logit-bias key, both file:line-verified there), and this run's own
off-card verification (section 4). The manager may still want a review pass over the two; recorded as open
question 2.

## 1. The base: int-138a passed, rc9's fixes were owed

int-138a's verdict is MERGE-WITH-NITS (f2b05ee6a4's REVIEW-RESULT.md, the base's own, kept): a pass with two
stale-wording nits. The branch was fast-forwarded onto it (no commit of its own), its two nits fixed first
(commit f11600e363): NIT-1 serve/loop_guard.py:27's hesitation table row still read "=0 turns the score off"
against the same docstring's updated Off: paragraph - reworded to the =1-on framing; NIT-2
serve/test_loop_guard.py:260's Hesitation docstring stale since the flip - reworded to off-by-default.
serve.test_loop_guard re-run 92 OK (the count int-138a's review recorded). Docstrings only.

The plan's rc9 clause fired: `merge-base --is-ancestor` showed 5d35aa28e6 (the v1.3.7-rc9 tag: the turn-save
handover), e6900dc147 (rc8: the HIP capture-wait) and 1ecf31a14a (opus-capture-fix2: the kept-slot trim K/V
residency) all ABSENT from int-138a and present in v1.3.7-rc9 - so rc9's lineage (rc3..rc9: the Metal MTP guards,
the Pascal dp4a table-by-value fix, the Metal slot-watchdog ordering + long-answer gate, the gfx12 batch-stack
defaults drop + checkpoint-restore crash fix, the capture-wait + K/V residency, the turn-save handover) was merged
into the base first (commit cf4d947d3f), before any port. Conflict: REVIEW-RESULT.md only (modify/delete - rc9's
release tree deleted it, the base carried int-138a's review record): kept the base's (ours), the house way.
REPORT-slot-picture-saves.md auto-deleted by the merge (rc9's release cleanup; int-138a never touched it) -
accepted, the plan's no-REPORT-files rule points the same way. Auto-merges verified for both intents: mtp.cpp
carries rc9's four Metal guards AND int-138a's MTP-pass half; CMakeLists.txt, CHANGELOG.md, NOTICE.md,
docs/SETTINGS.md both sides; VERSION -> 1.3.7-rc9.

## 2. The eleven merges, in the plan's order

Every merge is `--no-ff` with one commit each; REVIEW-RESULT.md conflicts (the branch's review vs the base's
int-138a review) resolved house-style - the base's kept, the branch's review copied to `scratch/inputs/`; the
branches' REPORT/PLAN/FIX-REPORT files dropped from the tree per the plan (copies under `scratch/inputs/`);
NOTICE.md conflicts resolved keeping both credits. No merge brought a conflict marker into the tree (git grep
clean at the end).

1. **port-ple-reopen-hang** (7385ea0de3) - Strata #9493's PLE re-open hang (basalt edd09ff3f): PleReader::open's
   failure path set max_inflight before the slots were set up, so a failed re-open's close() drained slots never
   in flight (hang); max_inflight now set once every slot is free, reset at close; the branch's test pins a
   re-open past EOF with a watchdog, both io_thread modes. No review record (section 0). No conflicts (NOTICE.md
   auto-merged). Merge ef7d61a71f. No nits owed.
2. **port-sampler-nan-temp** (5b391e317d) - Strata #9485's NaN/tiny-temperature greedy normalisation: 17
   non-test sites routed through sampler.hpp's kSampleTempFloor helper (`p.greedy || !(temperature >
   kSampleTempFloor)`); t <= 0 and t > FLT_MIN byte-identical, the review's exact-by-construction. Verdict
   MERGE-WITH-NITS. Conflict: REVIEW-RESULT.md (keep ours). Merge 8f58f356b2; nits fixed 47f81e6f4d: NIT-1 the
   test's missing trailing newline, NIT-2 the floor check compared the header's literal against the same literal
   written out in the test (now <cfloat>'s FLT_MIN - the check says what its message claims), NIT-3
   sampler_parity.cpp's static_assert now over kSampleTempFloor; NIT-4 was the REPORT's muddled "17 -> 19"
   parenthetical - the REPORT is dropped, no action. OBS-1 (t == FLT_MIN exactly moves to greedy, one-ULP,
   deliberate, pinned) and OBS-2 (T = +inf still samples, pre-existing, out of scope): no action owed.
3. **port-logit-bias-key** (80ef488770) - Basalt 0f7ddf52 / PR #2439: the engine key's logit_bias= fragment prints
   nine significant digits (.9g) at BOTH key sites (serve/server.py's bias_key, serve/logit_bias.py's engine_key +
   its cached copy) - the default six digits rounded -99.99999 to -100, which the engine maps to -inf, so a
   client's heavy suppression became a token ban. No review record (section 0). Conflict: NOTICE.md (the branch's
   credit vs int-138a's mtp-runkeys credit: kept both). Merge b64ad97d4b. No nits owed. No card owed (the
   shortlist: "all hosts, serve-side, CPU-only serve tests").
4. **port-lane-mgpu-race** (69845c1dc6) - Maya ac58f5ce41's ling/hy4 Lane multi-GPU race: hy4::Lane::parallel_for's
   shared-stats bookkeeping gets a call mutex, ling_model's shared stats counter atomic-guarded; the regression
   test (4 concurrent callers x 400 rounds x 32 items, 120 s timeout so a regression fails as a timeout not a
   six-hour CI job) is a new root-CMake target; tests.yml's Linux-runner count 83 -> 84. Verdict MERGE, no
   code-level nit (five INFOs, none action-owed - INFO-4's licence call, credited port vs idea-only, is the
   manager's; the branch's credit stands as written). Conflict: REVIEW-RESULT.md (keep ours). Merge 192af36439.
5. **port-iq1s-shiftmask** (c2e4d01ea7) - Basalt ed2dc00b / PR #2392's shift-and-mask extraction: the new helper
   header packed_byte.hpp (theirs as-is, minus pack_scale_min) replaces the (const uint8_t *) &qs_packed casts on
   the get_int_b2 results across iq_kernels.cu (all 28 sites, the two IQ1_S paths), moe_mmq.cu's strata_q2_kernel
   and s2_expert_grouped.cu's chunk_dot - CUDA 13.2's cicc miscompiled the cast, so a table index reached past
   the table and batched prefills of 56+ tokens turned to gibberish. Verdict MERGE-WITH-NITS. Conflicts: NOTICE.md
   (kept all three credits) + REVIEW-RESULT.md (keep ours). Merge c7b8d04a62; NIT-1 fixed b21dba0e49 (the new
   header's missing trailing newline). INFO-1's coverage addition (prefill_fused_moe_test for the strata_q2_kernel
   hunk) goes to the manager's card list (section 6). The branch's three named test modules are all GPU tests
   (cudaMalloc/kernel launches throughout) - the manager's.
6. **port-schema-refs** (fb325b0a82) - Strata #6315's tool-call argument repair via #9599's reference resolution:
   serve/response_schema.py accepts local $ref/$defs and oneOf/allOf branches instead of rejecting them, resolving
   each local pointer the way Strata does (URI fragment percent-decoded before the JSON Pointer is split, RFC
   6901, array indices followed as well as dictionary keys). Verdict MERGE (the previous review's blocking
   finding - the non-hermetic default-off test - fixed on the branch, f272f28f3f). Conflict: REVIEW-RESULT.md
   (keep ours). Merge a003510bb7. FIX-REPORT.md + REPORT dropped (copies under scratch/inputs/). **Follow-up
   efc5921db5**: the branch introduced the serve read of SAGUARO_SCHEMA_REFS with no docs/SETTINGS.md row, and
   tools/test_settings_doc.py's test_server_and_installer_reads_are_documented (every SAGUARO_* read by serve/ or
   saguaro.py needs a row) fails on it - the gate existed at the branch's own base and the read is new there, so
   the branch was red against its own base's gate and its review (which ran check_non_linux but not
   test_settings_doc) missed it. The row joins the main settings table's end, house style (default off, what on
   accepts and resolves, what off keeps, the pinning test). 5 OK after.
7. **port-convcache-publish** (537b37ec12) - Strata #9486's transactional ConversationCache::put: put() publishes
   a parked conversation's entry with the stamps_/disk_ deques rolling back on failure, the pattern put_exchanged()
   already had upstream. Verdict MERGE (three INFOs, none blocking, none action-owed). Conflict: REVIEW-RESULT.md
   (keep ours). Merge 88a5b45c67. No runtime switch (the fix is unconditional; SAGUARO_BUILD_CONVERSATION_TESTS
   is the build option that registers the test target only).
8. **port-save-pingpong** (1f8b1dfa82) - Strata PR 4411's FileSink ping-pong: conversation_file.{hpp,cpp}'s save
   pipeline moves to two 16 MiB buffers with a lazily started writer thread (hand_off/run_writer/drain_sync); the
   byte stream is identical by construction (the twin test pins it byte for byte), a writer failure latches, the
   synchronous drain stays the fallback, the preflight reserves 2 x 16 MiB. generate.cpp's change is comment-only.
   Verdict MERGE, no nit at nit level or above (four INFOs: the write_fault/cancelled seam ordering is
   test-seam-only; the intermediate SESSION progress lines now carry the writer's completed bytes - monotonicity,
   the done<=total bound, the final line at the file size and the heartbeat cadence all hold, nothing in-tree
   parses the intermediate values; the serialized fallback is silent, disclosed; the review re-ran the PR's own
   TSan gate green). "There is no switch and none is owed." Conflict: REVIEW-RESULT.md (keep ours). Merge
   98f6ad2d18.
9. **port-session-ladder** (484893125b) - Strata #4306+#4307's session ladder + unload: the plan's audit gate
   fired - the port does NOT apply to this tree (every serve-side anchor both PRs modify or assume is absent: no
   ConvCacheLog class, no drain_events/request_trace/slot_save_path/ensure_loaded/encode_prompt/begin_request/
   restore_after_load, no serve/server_parts/ package, no engines/qfn/serve/ or generator pair, no docs/DETAILS.md,
   no bare POST /unload - ours are /models/unload and the Ollama keep_alive=0 path), and the PR's own test trio
   cannot even import against serve.server as it stands. The review re-verified every absence independently.
   Verdict MERGE-WITH-NITS; NIT-1 is a report-accuracy nit (REPORT:21's "the tree's only parser" claim is
   over-broad - the tools/ parsers restore_check/soak_report exist; the scoped conclusion unaffected) - the REPORT
   is dropped per the plan, so there is no tree change to make; the disposition is recorded here. The merge's
   tree diff against its first parent is empty, the house pattern int-138a's merge 4 used. Merge c074563341.
10. **port-q8v70-turing** (a371bcae3c) - Strata PR #9434's STRATA_Q8_V70-on-Turing: DID NOT APPLY - the PR's
    subject is absent here (zero hits for q8_v70_kernel/q8_v70_on/STRATA_Q8_V70/q8_v70 in the worktree); upstream's
    code half is +5/-5 in Strata's own native_mmvq.cu widening a device guard around a kernel this tree does not
    have, so porting it would mean writing the whole base kernel first - a new kernel, not a port of this diff.
    The audit's other question holds: our decode does run 2-4-column dense Q8_0 GEMVs (the verify window's
    multi-column MMVQ, kVerifyMaxT = 8), and Q8G already takes them on sm_75. Verdict MERGE, no nits, three INFOs
    (none changes the verdict). The merge's tree diff is empty. Merge 4f5fbadc7e.
11. **port-zerocopy-combine** (43989fa4d3) - Strata PR 9539's zero-copy combine half: combine_topk_vec4_hits'
    hit-row read is 0.0f + hit and parts4 is never read for it (bitwise what the zeroed row plus moe_hit_add's
    add gave - every existing source of a hit row's part is +0.0, the review's invariant argument, now named in
    the header contract), and verify.cpp gains SAGUARO_ZERO_COPY_COMBINE (zc_here: the combine reads the CPU's
    missed rows from the pinned m_ymiss_ in place, the window's copy launch and the parts_out round-trips
    dropped). Their DMA half is N/A (no ADAPT_FETCH here). The parity test's new block pins the old path vs the
    new kernel vs the host replay by memcmp, n=1..8, NaN-poisoned hit rows pinning "never read" by value - a card
    test. Verdict MERGE-WITH-NITS. Conflicts: NOTICE.md (kept both the save-pingpong and zerocopy credits) +
    REVIEW-RESULT.md (keep ours). Merge 298e5152ae; nit 1 fixed 46f500c17a (native_multi_parity.cpp's new summary
    label was 65 characters in the %-52s column - shortened to 45, inside the column, the fused/zero-copy detail
    staying in the block's code comment); nit 2 (the block's weights are never 0, so the w==0 skip is not pinned
    against a poison row) is the review's own "optional follow-up, not owed" - left; nit 3 (stamp(l, 23, grp)
    still fires on the zc_here path, so the profiler's stage-23 count includes zero-copy windows) is "harmless,
    and arguably right" - profiling semantics only, left. The switch ships default-off (house rule: on only after
    the manager's exact AND faster A/B).

## 3. The switch table (for the manager's card batch)

| port | on/off env | default | turns on | turns off | notes |
| --- | --- | --- | --- | --- | --- |
| ple-reopen-hang | none | - | - | - | unconditional fix (max_inflight ordering); no new SAGUARO_ key |
| sampler-nan-temp | none | - | - | - | unconditional routing fix; t <= 0 / t > FLT_MIN byte-identical |
| logit-bias-key | none | - | - | - | unconditional .9g at both key sites; serve-side |
| lane-mgpu-race | none | - | - | - | unconditional call mutex + atomic stats counter |
| iq1s-shiftmask | none | - | - | - | unconditional read replacement; bit-exact by construction |
| schema-refs | SAGUARO_SCHEMA_REFS | off | `1` (any value not in ""/"0") | "" or 0 | serve/response_schema.py:15; docs row added efc5921db5; both arms pinned by serve/test_responses_schema.py |
| convcache-publish | none (runtime) | - | - | - | unconditional transactional put; SAGUARO_BUILD_CONVERSATION_TESTS is a build option for the test target only |
| save-pingpong | none | - | - | - | "there is no switch and none is owed" (the review): bytes identical by construction |
| session-ladder | n/a | - | - | - | audit-only, no code |
| q8v70-turing | n/a | - | - | - | audit-only, no code; the PR's STRATA_Q8_V70 does not exist in this tree |
| zerocopy-combine | SAGUARO_ZERO_COPY_COMBINE | off | atoi != 0 | unset / 0 | verify.cpp's zero_copy_combine_on; NEUTRAL in the repeatable registry; on the 9070 XT it needs SAGUARO_FUSE_WAIT=0 on BOTH arms or it silently does nothing there (fuse_wait_on defaults on for gfx12); default on only if exact AND faster |

## 4. Tests run (off-card, CPU-only, one module at a time)

Interpreters: /opt/llm/saguaro/.venv/bin/python for the serve/tools suites (the system python3 lacks jinja2);
g++ 14.2.0 for the C++ modules. Builds: scratch/build-root (root project, MAYA_BUILD_TESTS=ON), scratch/build-qfn
(engines/qfn, SAGUARO_BUILD_CONVERSATION_TESTS=ON, SAGUARO_GGML_DIR=scratch/llama-cpp), scratch/build-rc9 (a
pristine v1.3.7-rc9 tree under scratch/rc9-tree, for the flakiness comparison - section 5). The pinned llama.cpp
(3cf03257f2) was shallow-fetched into scratch/llama-cpp for --ggml-dir.

| module / check | result |
| --- | --- |
| ple_reader_test --selftest (g++ -std=c++20 -Wall -Wextra, the branch's own build method) | rc 0; the new past-EOF re-open watchdog pin passes in both io_thread modes |
| sampler_greedy_temp_test (g++ -std=c++20 -Wall -Wextra -Werror) | ok, 24 checks (the review's count) |
| sampler_parity.cpp g++ -fsyntax-only (stub cuda_runtime.h + metal/include + STRATA_VERSION; host-only, no device syntax) | rc 0 |
| mtp_pass_rows_test (g++ -std=c++20 -Wall -Wextra -Werror; mtp.cpp touched by merge 2) | ok |
| hy4_lane_concurrent_test (root cmake build) | PASS (4 callers x 400 rounds x 32 items) |
| serve.test_server | 248 OK (incl. the new test_logit_bias_key_nine_digits) |
| serve.test_responses_schema | 15 OK skipped=1 (the skip: optional OpenAI SDK not installed - the review's record); on-arm SAGUARO_SCHEMA_REFS=1: 15 OK skipped=1 (the report's card-box expectation, run here) |
| serve.test_loop_guard | 92 OK (the base nits) |
| serve.test_models | 70 OK (the 138a review's count) |
| serve.test_new_engines_ui | 47 OK (the two pre-existing ResourceWarnings at :652/:661, as int-138a's review disclosed) |
| serve.test_legacy_env_warn | 13 OK (the env-switch registry intact) |
| tools.test_settings_doc | 5 OK (after efc5921db5's row; failed 1 before it - section 2.6) |
| tools.test_repeatable_switches | 5 OK (the zerocopy review's count) |
| tools/gen_env_switch_table.py --check | rc 0 |
| conversation_cache_publication_test (g++ -std=c++20 -O2) | PASS "1120 cases, 148 injected failures, all consistent" (the review's exact result) |
| conversation_cache_test (g++ -std=c++20 -O2) | 4864 checks passed (the manager list's second test, run here) |
| conversation_file_test (g++ and the cmake build) | 267 checks rc 0 (the review's count) |
| loop_adapter_test (g++ and the cmake build) | 344 checks, 0 failed rc 0 |
| session_dir_test (cmake build) | 191 checks rc 0 |
| session_save_reclaim_test (cmake build) | 124 checks rc 0 |
| session_log_test (cmake build) | 85 checks rc 0 |
| turn_save_test (cmake build) | 150 checks - FLAKY, 1/10 runs, pre-existing in rc9: section 5.1 |
| tools/check_non_linux.py --ggml-dir scratch/llama-cpp | 31 of 31 rc 0 (mtp.cpp's pre-existing skip gone with the fetch; verify.cpp/mtp.cpp compile-check in both worlds - run after merges 2, 5, 11 and the final tree) |
| tools/check_hip_compat.py | rc 0 (run after merges 2, 4, 5, 11 and the final tree; the SyntaxWarning at <string>:1 is the tool's own pre-existing output) |
| native_multi_parity.cpp g++ -fsyntax-only (stubs) | rc 0 (host-only; the real CUDA/HIP compile and the parity run are the manager's) |

The plan's "nvcc/hipcc -fsyntax-only on touched files" clause: neither toolchain is on this host's PATH (int-138a's
review recorded the same). The clause is satisfied as far as this host allows - check_non_linux's two-world
compile over the touched host sources (31/31), check_hip_compat's CUDA->HIP name mapping over the tree, and
g++ -fsyntax-only over the touched host-only files (sampler_parity.cpp, native_multi_parity.cpp) - and the real
CUDA/HIP compile-and-link of every touched .cu/.cpp engine file is the manager's engine build (section 6.1),
which every branch's review already names as its compile gate.

## 5. Findings and open questions

1. **turn_save_test is flaky - pre-existing in v1.3.7-rc9, not from any merge here.** "FAIL: handover: the
   reset's second land_turn" (turn_save_test.cpp:426) fails ~1 run in 5-10 on this host. Provenance:
   turn_save_test.cpp, session_dir.cpp and session_dir.hpp are byte-identical between v1.3.7-rc9 and this tree
   (git diff empty - none of the eleven merges touched them), and a pristine rc9 build (scratch/build-rc9) fails
   at the same rate (1/10, same message). The race is provable from the code: SessionDir::turn_write pops the job
   from turn_jobs_ BEFORE the write (session_dir.cpp:630-631) and sets saved_tokens only after it completes
   (:693), while the test's `sd.land_turn(ta) || ta->saved_tokens.load() == 5200` fallback misses the
   popped-but-not-landed window (the second land_turn sees no queued job -> false; the write is still in flight
   -> saved_tokens still 4000). NOT fixed: it is not a review nit and not a merge conflict, and the fix (widening
   the test's window or changing land_turn's contract) is a semantics decision on rc9's handover feature - the
   manager's call. Until then, a CI gate on turn_save_test will flake; the other 149 checks pass on every run.
2. **ple-reopen-hang and logit-bias-key carry no review record** (section 0). Merged on the plan's explicit list
   + shortlist-138's verified ranking + this run's off-card verification. If the manager wants the house review
   bar on them, the two branches' diffs are small (3 files +26 / 4 files +46) and the off-card evidence above
   stands ready for it.
3. **schema-refs was red against its own base's settings-doc gate** (the undocumented SAGUARO_SCHEMA_REFS read;
   fixed efc5921db5). Its review missed it because it did not run test_settings_doc - worth knowing when the
   manager weighs the two unreviewed branches (section 5.2) against the reviewed ones.
4. **nvcc/hipcc absent on this host** (section 4): the syntax-check clause's real compile is the manager's.
5. **lane-mgpu-race's INFO-4 licence call** (credited port vs idea-only) is the manager's; the branch's NOTICE
   credit stands as written.
6. **VERSION is 1.3.7-rc9** (the rc9 base merge brought the release lineage's stamp). The 1.3.8 bump + the
   CHANGELOG move remain the manager's, as int-138a's report 7.1(b) assigned them.
7. **The remote carries no q1-port-* branches** (section 0): the eleven merged as local branches of the shared
   repo. If the manager expected them pushed to the saguaro remote, they are not there.

## 6. GPU tests left to the manager (the card batch)

Gathered from every branch's review/report card list; <= 5 min each unless noted:

1. **The engine build, CUDA sm_75 (+ the P40 box's CUDA 12.x sm_61, + the HIP build where the box has one)** -
   every branch's compile gate, and the only compile check for sampler.cu, native_moe.cu, iq_kernels.cu,
   s2_expert_grouped.cu, moe_mmq.cu, ling_model.cu and native_multi_parity.cpp's device side. Pass = it compiles
   and links; the hip-compat gate is green, so a break here would be a surprise worth a bug report.
2. **sampler**: `ctest -R "^sampler_parity"` when the engine is next on a card (the three entries, fixture 19's
   NaN/tiny-temperature greedy pin) - recommended, not a gate.
3. **zerocopy-combine**: build + run native_multi_parity (expect "native_multi_parity OK", the new hits-added
   line bitwise, 8 cases); then the 0-ULP parity A/B on T4 and P40 RAM-expert decode, SAGUARO_ZERO_COPY_COMBINE
   unset vs =1, --expert-cache pinned for both arms, tokens/logits bitwise; then the decode tok/s A/B, same two
   arms. On the 9070 XT: SAGUARO_FUSE_WAIT=0 on BOTH arms or the switch silently does nothing there. House rule:
   default on only if exact AND faster; until then it stays off as shipped.
4. **lane-mgpu-race** (a 2-GPU box): the race's trigger regime - ling with --gpus 0,1, pipelined prefill live (8k+
   token prompts, no --ep-prefill), experts not host-pinned or SSD-backed, 10-20 prompts back to back; pass = no
   SIGSEGV/crash/restart, answers sane, the fetch counters (ram_fetch/ssd_fetch/cpu_lane/admitted) move and
   report; then the single-GPU arm (--gpus 0, identical behaviour to before); optionally ctest -R
   hy4_lane_concurrent_test (seconds, any configured build tree).
5. **iq1s-shiftmask**: mmq_qwen4_parity (the load-bearing regression gate + the suite's only IQ1_S parity check;
   expected pass as before - the port changes none of the kernels it runs); iq_parity + iq_multi_parity (26 of
   the 28 sites' formats, bitwise old-vs-new - the port is bit-exact by construction, any deviation is a port
   bug); prefill_fused_moe_test (INFO-1's addition: direct coverage of the strata_q2_kernel hunk); then the IQ1_S
   timing note - a UD-IQ1_S Qwen4 A/B on the card, decode t/s (the port's surface) and prefill wall-clock
   (expected neutral); iq_multi_parity --bench if a synthetic figure is wanted. No KL gate owed (bit-exact).
6. **save-pingpong**: an on-card save smoke with --session-dir (the restart-saves `disk` step's shape), reporting
   the save's MB/s line if the engine logs it; the bytes on disk are identical, so every existing save/restore
   check is the check. (The review re-ran the PR's TSan gate green; optional here.)
7. **ple-reopen-hang**: the engine build only (item 1) - the module is CPU/disk and its selftest ran here.
8. **convcache-publish**: the engine build (item 1 - the touched header is host-only and in generate.cpp's
   include chain); the two conversation tests on the card box's build (both run here off-card, green).
9. **schema-refs**: nothing on card (serve-side; both CPU arms ran here, section 4).
10. **logit-bias-key**: no card owed (CPU-only serve tests, ran here).
11. **session-ladder / q8v70-turing**: nothing owed (no code). The optional q8_gemv_bench confirmation (<= 5 min,
    any T4/sm_75 box): cmake --build build --target q8_gemv_bench, then ./build/q8_gemv_bench --cols 2,3,4 --ab,
    expecting Q8G to take every n_out >= 2048 shape bitwise.
12. **The turn_save_test flake** (section 5.1): if the manager wants it gated on CI, fix the window or the
    contract first; until then it flakes ~1 run in 5-10 on this class of host.

## 7. Hygiene

- 18 commits, each naming its files (no git add -A), no attribution trailers (git log's trailer scan over the
  range is clean), no git stash, no cd, no sub-agents, no questions asked.
- No REPORT/PLAN/REVIEW/FIX-REPORT file from any merged branch is committed (git ls-files over the tree: only
  the base's own REVIEW-RESULT.md, REPORT-int-138a.md and SWITCH-TABLE.md stand; REPORT-slot-picture-saves.md
  went with rc9's release cleanup, accepted). Every dropped file's copy is under the gitignored scratch/inputs/
  (20 files; logit-bias-key has none - it is a single-commit branch with no report).
- PLAN-int-138b.md stays uncommitted (the house way; the shared info/exclude names it, as it names
  REPORT-int-138b.md - the report is force-added past it).
- serve/qfn_engine.py untouched (0 lines in the range diff; the generator pair tools/saguaro/extract_qfn_engine.py
  is absent from this tree - deleted by an ancestor - so the re-extraction rule is moot, as every branch review
  recorded).
- scratch/ (gitignored) holds the run's artifacts: inputs/ (the review + report copies), the two build trees,
  the pristine rc9 tree + build, the shallow llama.cpp, the test binaries, the logs. Nothing outside the worktree
  was read, listed or written; the only absolute-path command was the allowed /opt/llm/saguaro/.venv/bin/python,
  and the cmake -D args used $PWD (the worktree itself).
- No GPU of any kind: no CUDA/HIP test binary was run, no engine started, no nvidia-smi/rocm-smi. Every test
  binary run here is pure CPU by its own guards (the ple reader is CPU/disk-only; the lane test is "no GPU, no
  model"; the session/conversation/turn-save tests are CPU; the sampler test is header-only; the python suites
  are serve-side). The GPU list above is entirely the manager's.