VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT - host-guarantee-l1-l2 (L1 + L2)

Reviewed `git diff ba4dc3f9bb7b83bda264738a753e92c64870262a..HEAD` (base 1.4.0-beta.9) against
PLAN-host-guarantee-l1-l2.md and REPORT-host-guarantee-l1-l2.md. Branch commits: a0f1b6739 (L1),
2a47f7eed (L2), 0cf6da3df + eee388671 + 9ef609f35 (REPORT). Diff touches 3 source files
(engines/qfn/include/strata/core/host_grow_room.hpp, engines/qfn/src/core/host_grow_room_test.cpp,
engines/qfn/src/program/generate.cpp) + the report. No correctness bug found; no required plan item
absent; no test weakened or flipped. Two non-blocking nits below.

I re-ran every CPU test the plan names (results under "Tests I ran"); all pass and match the report's
figures (49 checks; 16/16; rc 0).

## Findings

### Nits (non-blocking - merge is fine, fix at leisure)

- N1 (L2, cosmetic message inaccuracy on an exact tie). generate.cpp:17308-17312 prints "the
  SAGUARO_KV_HOST_MIB cap of N MiB binds the guarantee at C cells (the RAM above would hold more)"
  whenever `host_guaranteed == cap_cells_h`. If the cap's cells equal the RAM-derived figure exactly,
  the RAM would hold *exactly* C, not "more" - the parenthetical is then wrong. Rare coincidence
  (cap_cells = host_cap/ceil(reserved/max_context) landing exactly on room/per_cell_bytes); the cap is
  still a legitimate name for a tie, so this is wording only. The L1 tie has the same shape and is
  already flagged by the coder as open question 1 (REPORT-host-guarantee-l1-l2.md:61-62).

- N2 (test-coverage gap, not a plan-item gap). The two NEW message strings are not pinned by any test:
  the host-binding WARNING (generate.cpp:17352-17361, "the binding limit is the host RAM ... the card's
  own bound is M") and the cap-binds line (generate.cpp:17308-17312). serve/test_paul_kv_giveway.py:305
  pins only the OLD card text ("be reached on this card even after the expert cache gives all it can"),
  which survives verbatim in the else branch (generate.cpp:17362-17369). The L1 *selection* is well
  tested at the predicate level (host_grow_room_test.cpp:150-156, five checks incl. both binding cases,
  the tie, and the unjudged host), and generate.cpp is not unit-testable in this harness, so the plan's
  "test the message choice for both cases" is met where it can be - but a future refactor could drop or
  reword the host/cap lines without a test failing. A source-pin (assertIn) for the two new strings, as
  exists for the card text, would close it. The manager's owed GPU checks (REPORT:52-56) cover the live
  strings in the meantime.

### Checks that passed (no finding)

- Correctness of L1 selection. host_grow_room.hpp:124-126 `host_ram_binds(card, host) = host <= card`
  is correct against the printed `guaranteed = min(card_guaranteed, host_guaranteed)` (generate.cpp:17337)
  and the WARNING gate `guaranteed < o.max_context` (generate.cpp:17350). card_guaranteed is uncapped
  (generate.cpp:17336) but host_guaranteed is always <= max_context, so the comparison still names the
  true minimum in every case that reaches the WARNING; the degenerate card_guaranteed == 0 (per_cell == 0)
  falls to the card text, unchanged from before.
- Correctness of L2 arithmetic. cap_cells (host_grow_room.hpp:68-72) divides the cap by the per-cell COPY
  bytes rounded UP, so it never over-claims (the answer is <= what the cap holds); this matches the cap's
  enforcement, which bounds g_kv_host_bytes - the pinned K/V copies only, never the park pool's image
  (layer.cpp:817-823 host_cap, layer.cpp:1585/1658/1735 the refuse checks). The image is accounted for
  independently by the RAM-derived term (per_cell_bytes = copy + image, host_grow_room.hpp:74-77, 99), and
  when the cap binds (cap_cells < RAM-derived) the image provably still fits (cap_cells*(copy+image) <
  room), so min(RAM-derived, cap) at host_grow_room.hpp:99-101 yields a reachable guarantee. The MiB->byte
  shift (`<< 20`, generate.cpp:17289) matches layer.cpp's host_cap exactly. Unknown RAM stays unjudged with
  a cap set (host_grow_room.hpp:96, tested host_grow_room_test.cpp:175-176).
- Feature-OFF paths byte-identical. With SAGUARO_KV_HOST_MIB unset, cap_bytes_h = cap_cells_h = 0
  (generate.cpp:17288), guaranteed_cells' `if (cap > 0)` is skipped (host_grow_room.hpp:100) and the
  cap-binds line is suppressed (generate.cpp:17308) - the host line and WARNING are unchanged (the only
  edit to the host line is argument alignment whitespace, generate.cpp:17304-17306; format string intact).
  L1's card-binding branch is the old text verbatim with the old args (generate.cpp:17362-17369), pinned
  by serve/test_paul_kv_giveway.py:305-306 and passing.
- Locks / threads / stdout interleaving. The diff adds no lock acquisition (nothing nested), no thread,
  and no stdout write - all new output is stderr via fprintf (generate.cpp:17308-17312, 17352-17369),
  alongside the existing stderr lines, so no new interleaving surface.
- Generated file untouched correctly. serve/qfn_engine.py is NOT in the diff. It is a self-declared source
  ("This file is the source: edit it directly", serve/qfn_engine.py:2), not a build product, and the
  generator the brief names (tools/saguaro/extract_qfn_engine.py) does not exist in this worktree. The
  change is in the C++ source generate.cpp, which is correct; no generated artifact duplicates the
  WARNING/guarantee strings (only generate.cpp, its test, and the two reports carry them).
- Tests really exercise the change. host_grow_room_test.cpp:150-177 calls the new host_ram_binds, cap_cells
  and the cap-parameterised guaranteed_cells on Paul's round-2 numbers, through the same call shape
  generate.cpp uses; 49 checks pass (38 prior + 5 L1 + 6 L2), figures match the report (434,697 from RAM,
  270,774 under a 6000 MiB cap). No existing assertion was altered or removed (the test diff is additive).
- Scope / hygiene. The "other"-growth item (paul-oom-followups') is untouched - the diff is confined to the
  three host-guarantee files. No absolute paths outside the repo, no secrets, in the diff or the report.

## Plan conformance

| # | Plan requirement (PLAN-host-guarantee-l1-l2.md) | Status | Commit / evidence |
|---|--------------------------------------------------|--------|-------------------|
| 1 | L1: card WARNING names the real binding limit (host RAM vs card slot budget), from the same numbers host_grow_room already has; test the message choice for both cases | done | a0f1b6739 - host_ram_binds (host_grow_room.hpp:124-126), WARNING branch (generate.cpp:17350-17370), 5 checks (host_grow_room_test.cpp:150-156) |
| 2 | L2: guaranteed_cells counts the SAGUARO_KV_HOST_MIB cap - guarantee = min(RAM-derived, cap's cells); unit test in host_grow_room_test (SAGUARO_BUILD_CONVERSATION_TESTS build) | done | 2a47f7eed - cap_cells (host_grow_room.hpp:68-72), cap param (host_grow_room.hpp:93-102), load reads cap (generate.cpp:17288-17294), 6 checks (host_grow_room_test.cpp:158-177) |
| 3 | Commit per item | done | a0f1b6739 (L1), 2a47f7eed (L2) - separate commits |
| 4 | REPORT-host-guarantee-l1-l2.md | done | 0cf6da3df, figures corrected eee388671 + 9ef609f35 |
| 5 | CPU only (no GPU: no nvcc, no engine, no nvidia-smi) | done | report states CPU only; I re-ran the CPU tests only (below) |
| 6 | Do NOT touch the "other"-growth item (paul-oom-followups owns it) | done | diff scoped to host_grow_room.hpp / host_grow_room_test.cpp / generate.cpp only |

No item is absent or deferred; nothing was weakened. Verdict therefore stands at MERGE-WITH-NITS.

Rules checked: none touched - the change adds no SPEC rule and alters no rule definition. The load WARNINGs
it edits carry the standing "context wins over the caches / a conversation is never refused or truncated
mid-answer" contract (generate.cpp:17357-17358 and 17367), preserved verbatim in both L1 branches and
reinforced by L2 (the printed guarantee no longer claims cells the cap would refuse); the D-019 host reserve
referenced in host_grow_room.hpp is unchanged. plans/arch-next/SPEC-saguaro.md is not present in this
worktree, so no SPEC rule ids could be cited.

## Tests I ran (CPU only, one at a time, as the plan names)

- `cmake -S engines/qfn -B scratch/build-qfn -DSAGUARO_BUILD_CONVERSATION_TESTS=ON` (CPU backend only) then
  `ctest --test-dir scratch/build-qfn -R '^host_grow_room_test$'`: Passed. Direct run prints
  "host_grow_room_test: 49 checks passed" and "host-guarantee L2: 434697 cells from the RAM, 270774 under a
  6000 MiB cap" - matches REPORT-host-guarantee-l1-l2.md:42-43 and :37-38.
- `/opt/llm/saguaro/.venv/bin/python -m unittest serve.test_paul_kv_giveway`: Ran 16 tests, OK - the module
  pins the card WARNING string (serve/test_paul_kv_giveway.py:305-306), which survives in the else branch.
- `/opt/llm/saguaro/.venv/bin/python tools/check_env_ban.py`: rc 0, "3126 reads, all in the allowlist" -
  the new `std::getenv("SAGUARO_KV_HOST_MIB")` (generate.cpp:17288) is allowlisted
  (config/env_reads_allow.txt:715), matching REPORT:48.

I did not re-run the report's `g++ -fsyntax-only` on generate.cpp (it needs the CUDA headers for the include
only); the new code's types/signatures were checked by hand against host_grow_room.hpp and match, and the
header itself compiles clean via host_grow_room_test.

## GPU checks owed to the manager (not run here - cards serve other work)

Carried from REPORT-host-guarantee-l1-l2.md:50-57, unchanged by this review:
- Paul long-ctx on beta.9+: with host RAM binding, the CUDA0 WARNING names the host RAM and quotes the card's
  own bound; with the card binding, the old card text stands.
- A load with SAGUARO_KV_HOST_MIB under the RAM's room: the host guarantee line prints the cap's cells, the
  cap-binds line appears, and the guarantee is reachable (no mid-conversation cap refusal).
- CUDA sm_75 full compile+link of engines/qfn (generate.cpp changed; only a host syntax check was done here).