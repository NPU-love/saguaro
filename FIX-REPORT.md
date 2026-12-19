# FIX-REPORT - paul-oom-followups (review verdict FIX-FIRST)

The review's findings, each mapped to the commit that answers it, or to the reason none does. The review's
text: scratch/REVIEW-RESULT-followups-worktree.md. It was the uncommitted REVIEW-RESULT.md in the worktree.
The committed REVIEW-RESULT.md is still paul-oom-140b6's review, restored as asked.

| Finding | Answer |
|---------|--------|
| M1 (FIX-FIRST): item 2's read-time gate is unreachable (the tick never runs mid-read) | 5136ad38a removes the dead gate (the old quiet guard is back). The trace of ref-b8 shows the floor crossings were not reads: they were the host clear's `hbroker->regrow()` re-pinning the whole trimmed tier into MemAvailable on the serve thread (11.8 s "park tick" stall at 04:31:57-04:32:09, floor at 04:32:05; kill at 04:32:48-56 with no sched.resume). During the reads the tier was empty (ledger 0.00 from 04:28:01 to 04:31:33), so a read-time give had nothing to give. The clear now asks the background take-back for one round capped by `clear_take_back_bytes` (D-019's reserve + the K/V's room to the guarantee). Test: host_grow_room_test drives both b8 episodes on a fake tier + fake MemAvailable. The report's item 2 text is rewritten in the report commit (the one carrying this file). |
| L1: report guarantee arithmetic mixes two figure sets | the report commit (the one carrying this file): the logs' set (449,955 / 450,812 at 33.0 KiB -> ~343K at 43.3 KiB) and the test's set (434,697 -> ~326K) are named apart, and the configured value is 1,048,576 |
| L2: the per-cell term under-covers the linear "other" rate, inside the margin | no code change (an observation, already disclosed). The card check reads the new "turn saves" / "PLE rows" columns, and expects "other" not to reach zero |
| L3: report citations (old gate lines, ngram.cpp path) | the report commit (the one carrying this file): 26090-26091, engines/qfn/src/kernels/ngram.cpp. The item 2 citation went away with the rewritten section |
| INFO: ref-b8/ untracked at the repo root | left untracked (the manager's evidence placement, identical to ref/); nothing commits it |
| INFO: item 1 / item 3 verified | nothing to do |

Tests (CPU only, CUDA_VISIBLE_DEVICES empty, TMPDIR and build dirs under scratch/):
- engines/qfn Ninja build with -DSAGUARO_BUILD_CONVERSATION_TESTS=ON (scratch/build-cpu): 291 targets, ctest 89/89 passed.
- host_grow_room_test: 52 checks. giveback_policy_test: 38 checks.
- serve.test_paul_kv_180k_2: 16 OK. serve.test_paul_kv_giveway: 16 OK. The full `python3 -m unittest discover -s serve -t .` run is in the hand-back.
- generate.cpp: nvcc 13.1 -arch=sm_75 -c rc 0, and g++ -fsyntax-only over the fake CUDA headers rc 0.

Card check for the manager (Paul, run 3's long-ctx config):
- After each mem.pressure_host_exit, sched.resume prints promptly.
- No multi-second "stall N ms: park tick" follows a clear.
- No pressure_host_enter cause=floor right after a clear.
- The ledger's tier column stays where the cap allows it. On Paul past the K/V's room that is 0, and experts are read from the files.
- No "killed process" in dmesg past 438K.
- Decode speed vs run 3 (Paul's decode was 100 % VRAM hits, so the trimmed tier should not show).
- Also the full CUDA link and the HIP/Mac build of the changed TU.
