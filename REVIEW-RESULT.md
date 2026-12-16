# REVIEW-RESULT-mortar-restore-200k

**Verdict: MERGE-WITH-NITS**

Reviewed `git diff 38208bb6601ed592b675eb4f048f656ef629f41a..HEAD` (2 commits: `da816a1e9a` the CPU test,
`82c9809cca` the report; +275/-0, only `engines/qfn/src/core/session_dir_test.cpp` and
`REPORT-mortar-restore-200k.md`). No product code changed; `serve/qfn_engine.py` (generated) untouched; no other
generated file touched. No test changed from "answered" to "refused/fails"; the diff is purely additive (+100/-0 in
the test), so no existing assertion was weakened. No secrets, no repo-outside paths in the diff (the report names
mortar's paths as documentation only). The new test block was built and run CPU-only by this review (no CUDA/HIP
binary, no engine, no GPU): **201 checks passed** at HEAD, and the base commit's test binary gives **193** — exactly
the report's claim, +8 from the new block.

## Plan conformance (the plan's required items, binding)

The plan (PLAN-mortar-restore-200k.md) names no PLAN-UPDATE / RCA document as binding; none exists in this worktree.
Its three required items:

1. **"The cause with file:line and the log lines." — DONE** (commit `82c9809cca`, REPORT item 1), with the caveat
   below. Cause: the session folder's auto cap LRU-evicted the 200K conversation's file for the 1M conversation's
   larger save. Every file:line the report cites was checked against the worktree and is accurate:
   `session_dir_cap` `engines/qfn/src/core/session_dir.cpp:129-146`, `kDirKeepFree`
   `engines/qfn/include/strata/core/session_dir.hpp:70`, wiring `engines/qfn/src/program/generate.cpp:20258-20259`,
   the room callback `engines/qfn/src/core/session_log.cpp:742-745`, `make_room_locked`
   `engines/qfn/src/core/session_dir.cpp:1451-1480` (over/fits, refusal `:1476-1478`), `evictable_locked`
   `:1443-1449`, `drop_entry_locked` `:1295-1303`, `enforce_caps_locked` `:1482-1497` called at `open` `:265`, the
   identity peeks `:240-243`, the YaRN retry in `read_file` `:1244,1267-1292`, the log/event hooks
   `generate.cpp:20272,20274`, the 120 s turn-save delay `generate.cpp:20281`, the server's "lru" line
   `serve/qfn_engine.py:879-888` (arm `:883-884`), the gate's post-restart-only scan
   `tools/qwen4/long_ctx_check.py:457` with `LONGCTX_RESTORE_RE` `tools/release_gate.py:1149-1155`, and
   `wait_saved`/the NOTE `tools/qwen4/long_ctx_check.py:180-197,426-428`. The eviction-window arithmetic was
   re-derived from the code and is right: over ⟺ `F < need + keep`, fits ⟺ `F >= need + keep - a`, so the window is
   exactly `a` wide and the eviction leaves free at or above the reserve — which is why the restart's
   `enforce_caps_locked` kept the 1M file. The two alternatives the plan names are genuinely ruled out from the
   worktree: "never written" (no NOTE line in `ref/mortar.out:23-24` for grow-200k, so `wait_saved` matched; the
   gate prints it at `long_ctx_check.py:426-428`) and "not matched (identity)" (the 1M conversation restored under
   the same mechanism, `ref/mortar.out:26`).
   The caveat: mortar's `/tmp/qwen4-longctx-3l7ycvrj` server.log was **not** read — the plan asks for it via ssh but
   the run rules (binding, later) forbid any path outside the worktree, and the coder documented the conflict and
   handed the manager the one-line confirmation (`grep "least recently used" server.log server.out`). The "log
   lines" are therefore the exact strings the code emits, with their emitters — not the run's actual lines. See
   finding M1 for what that leaves unproven.
2. **"The fix (if eviction: the cap must hold the configured context's saves for every slot, or say why the eviction
   was correct and the gate's expectation is wrong)." — DONE** (commit `82c9809cca`, REPORT item 2), via the plan's
   explicit second branch: no code change, a justification. The justification holds: the eviction is the documented
   policy (`docs/SETTINGS.md:2584` — "The least recently used conversations go before a save that would cross it;
   one being read or written, or still held by a chat, never goes"), echoed at `docs/USING.md:310`, and pinned by
   the pre-existing tests `engines/qfn/src/core/session_dir_test.cpp:911-915` ("once let go, it is evicted like any
   other") and the free-disk-floor block `:919-1005` (the `--session-dir-no-reserve` arm `:996-1003`). Both saves
   plus the 16 GB reserve need ~32 GB free at the 1M save; the gate's both-conversations-restorable expectation is
   what mortar's disk cannot meet. The two follow-ups (make the gate eviction-aware; provision the disk) are
   correctly left as the manager's policy call — the plan's item 2 is satisfied by the justification branch.
3. **"CPU tests." — DONE** (commit `da816a1e9a`): one block ("mortars-restore-200k",
   `engines/qfn/src/core/session_dir_test.cpp:1006-1105`) pinning the RCA shape end to end through the folder —
   calibration, a save landing in the middle of the eviction window evicting the LRU older conversation, the folder
   staying under the cap, and the restart keeping the newer file while the evicted conversation's request is not
   restorable (`fetch` returns nothing) and the newer one restores at full token count. Verified by this review:
   built with the CMake target's own sources (`g++ -std=c++20 -O1 -Iengines/qfn/include` over
   `session_dir_test.cpp session_dir.cpp session_log.cpp conversation_file.cpp -pthread`), run CPU-only: 201 checks
   passed; the base commit's binary passes 193. The new block's eviction arithmetic was re-derived (with the
   `disk_space` seam the cap is `room - keep`, constant; free before the growth save is `dsize + keep - a_size/2`,
   over ⟺ true, fits ⟺ `b1_size <= a_size/2 + dsize` ⟺ true since the calibration asserts `dsize > a_size`) —
   deterministic, no real-disk dependence, temp dir cleaned up, and it follows the file's existing house patterns
   (`opts`/`conv`/`tokens`/`folder_bytes`, `fs::temp_directory_path()` like the d6/d7 blocks).
   The report's own "Rules checked" section is present (plan: REPORT + "Rules checked", no GPU — honoured).

No required item is missing or deferred, so no FIX-FIRST trigger fires.

## Findings by severity

### M1 (medium, report accuracy — item 1's timing detail is inference presented as fact)

The report states as fact *when* the eviction happened: "the 200K file survived until the needle save and was
evicted by it" and "The eviction is logged twice, during `grow-ctx` (≈120 s after the 1M needle turn …)"
(REPORT-mortar-restore-200k.md:36,63-64). None of that is verifiable from the worktree, and one load-bearing figure
is in tension with the code:

- **`need ≈ 13.5 GB` (the 1M needle save's bytes) is an inferred number, and append-mode saves write deltas.**
  `engines/qfn/src/core/session_log.cpp:722` — `start = have ? old.slot.end : kData` — an appending turn-save's
  `to_write` (the room callback's `need`, `session_log.cpp:742-745`) is the delta past the existing commit, so a
  needle turn's save is normally a few MB unless the garbage-triggered compaction branch
  (`session_log.cpp:726-734`) forces a full-file rewrite. The report offers no evidence for 13.5 GB; it scales the
  observed file sizes (13.7 GB / 1.047M tokens ≈ 13.6 KB/token) and assumes the needle save rewrote the file.
  The window's *width* (`a`) and the conclusion are scale-independent, but the window's *position*
  ([~26.9, ~29.5) GB) hangs on the figure.
- **A restart-time eviction alternative is not considered.** `open()` runs `enforce_caps_locked`
  (`session_dir.cpp:265` → `:1482-1497` → `make_room_locked(0)`), and at restart the same window applies: if free
  is in `[keep - a, keep)` ≈ `[13.4, 16.0)` GB, the restart itself evicts the LRU evictable file (the 200K one) and
  keeps the 1M file — the identical `ref/mortar.out` outcome (grow-ctx restore PASS, grow-200k no restore line),
  with the deletion line landing in the *post-restart* part of the log rather than the grow-ctx part. `ref/mortar.out`
  cannot discriminate between the two timings.
- The cause *class* the plan asked about — "was its saved file evicted (the session dir's size/LRU cap …)" — is
  robustly established either way, and item 2's justification is unaffected by which save/restart did it. But the
  report's prose ("That is exactly what happened here") overclaims what the worktree proves. The manager's
  on-box grep settles the timing; until then the report should say the eviction moment is inferred.

### N1 (nit)

Inferred quantities are presented as measured ones: "With mortar's figures (`need ≈ 13.5 GB` …)"
(REPORT-mortar-restore-200k.md:47) — mortar's figures were never read; only the file sizes (13.7 GB, 2.6 GB-scale)
come from `ref/mortar.out`. Worth a one-line hedge.

### N2 (nit, context for the manager — not a defect)

The new test's growth save finds *both* files idle/evictable (B's turn-1 file is flushed, not `State::writing`), so
it pins the LRU order (oldest evictable goes first) rather than the real run's "the file being written is immune"
rule — that rule is pinned by the pre-existing live block `engines/qfn/src/core/session_dir_test.cpp:895-915`. The
report's item 3 description ("evicts the least recently used older conversation and lands") is accurate about what
the test does, so nothing to change; noted so the manager knows the coverage split.

## Checks performed (per the brief)

- Correctness: diff is test + report only; no product path changed, so behaviour with any feature OFF is trivially
  byte-identical. The new test block's arithmetic re-derived above; no locks/threads introduced (the block is
  single-threaded, uses the file's existing `disk_space` seam and `check` helper).
- Generated files: `serve/qfn_engine.py` not in the diff; no generator owed (no engine change).
- Tests exercise the change: the only code change *is* a test, and it exercises the cap/eviction/restart mechanism
  through the folder's public API (`write`/`flush`/`fetch`/`open`) — run and passing at HEAD (201) and base (193).
- Plan conformance: all three required items done (list above); no weakened/changed assertions; commits are
  named-path, one per unit (test, then report), no Co-Authored-By / Claude-Session / Assisted-by lines (checked
  both commit messages).
- No paths outside the repo, no secrets in the diff. This review ran only the plan's named test module
  (`session_dir_test`), CPU-only, one at a time; scratch under `scratch/`; relative paths only.

## For the manager

- Confirm on the box (the one line the coder could not run): `grep "least recently used"
  /tmp/qwen4-longctx-3l7ycvrj/server.log /tmp/qwen4-longctx-3l7ycvrj/server.out` — this settles finding M1 (which
  save/restart evicted, and whether the line is in the grow-ctx or the post-restart part of the log).
- The plan's item-2 follow-ups are policy calls: make the gate eviction-aware
  (`tools/qwen4/long_ctx_check.py:451-474`), and/or provision mortar's disk / `--session-dir-no-reserve`
  (`engines/qfn/src/program/generate.cpp:20259`) so the both-conversations-restorable proof can hold.
- GPU tests left to the manager (none are owed by this diff — no product code changed): if the both-restorable
  proof is wanted, re-run the release gate's long-ctx step on mortar after the disk/reserve decision; the
  `session_dir_test` CPU module needs no GPU.

Rules checked: none touched
(plans/arch-next/SPEC-saguaro.md is not in this worktree/repo; the diff changes no product behaviour — a CPU test
block and a report only — so no SPEC rule is implicated.)