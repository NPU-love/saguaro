# REVIEW-RESULT - metal-ctx-check-1311

VERDICT: MERGE-WITH-NITS

Scope: reviewed `git diff 84a81a62e8..HEAD` (6 commits: 408765821d step 1 empty, 3b0a459075 step 2, a5374e95e5
step 3, bd93eb4123 step 4, 7e3ba3cca8 the CHANGELOG bullet, c493cdfd4e the REPORT; 8 files, +567/-8) against
PLAN-metal-ctx-check-1311.md and REPORT-metal-ctx-check-1311.md. Read-only: this file is the only thing written;
no GPU touched (two CPU-only g++ builds/runs below, nothing else); relative paths only.

The disclosed base fact holds and changes the verdict's frame: this 1.3.11-dev tree forked from 1.3.9 before the
1.3.10 guarantee lineage merged - `engines/qfn/include/strata/core/kv_ctx_guarantee.hpp` does not exist here and
`guarantee_ctx_at_load` appears nowhere in generate.cpp (both verified). The run built the check Metal-native on
this tree (ctx_check.h beside arena_budget.h) instead of porting a block that is not present; the report says so
up front, and the plan's premise ("v1.3.10 prints ... on CUDA/HIP") is addressed by that disclosure rather than by
a port. That is a faithful reading of the plan's items 1-4 on this tree.

## Plan conformance

| item | what the PLAN requires | state |
|---|---|---|
| 1 | find why the check is skipped on Metal (file:line) | done (408765821d, the empty investigation commit; findings REPORT §step 1). Spot-verified against this tree: the __APPLE__ branch of the RAM reading sets `m.available` but never `m.commit` (set only in the Linux branch, engines/qfn/src/core/expert_source.cpp:394; the Apple branch is at :473-482 as cited) so a `min(available, commit)` read is 0 on macOS; the host tier the guarantee would key on is serve-only (`qsa_set_host_elastic_main(o.serve)`, engines/qfn/src/program/generate.cpp:6621); the HMEM gauge is emitted only with elastic slots and a nonzero whole (generate.cpp:17043-17066's `if (!eslots_on) return;` + `h[1] > 0`) - never on Metal; 5e736824f0 ("the K/V never refuses a request within --max-context") exists in history as cited |
| 2 | run it on Metal with unified memory's numbers, the same warning format, never refuse | done (3b0a459075): `engines/qfn/metal/src/engine/ctx_check.h` (the pure arithmetic - `need` = slots x cells x per-cell bytes, `room` = available less the guard's floor with the 0 clamp, `fits` = `need <= room`, `ctx_fits` rounded down, the one-line `why`), `Window::ctx_figures` (window.cpp:3461-3482) + the `window_ctx_figures` seam (window.cpp:3689-3693), and the load block at generate.cpp:12495-12527 under `#if defined(SAGUARO_GPU_METAL)`, after the batch slots' init. No refusal path exists in the block (no return/exit; the load goes on - the 1.3.x rule). The plan's Mac case is pinned by the test: 2 x 1048704 x 14494 = 30,399,831,552 B need, 17.8 - 7.5 = 10.3 GB room, 355319 the context the room holds - all reproduced by my run below |
| 3 | expose need/room the same way CUDA/HIP does, so ctx-bar-unbacked's metric works on the Mac | done (a5374e95e5): `metal_kv_note` (generate.cpp:17001-17041), driven by `kmem_note`'s five existing call sites - :17077 (load), :18184, :19443, :24063, :29081 (all five verified) - emitting `HMEM <held> <whole> <slots> <per-slot...>` (whole = the check's need) and `KMEM 1 0 0 <available> <room>` (one unified card, no slot budget). The parse shapes match the server's untouched parsers: `serve/qfn_engine.py:1450-1458` (HMEM: pinned/whole/slots + per-slot bytes) and :1459-1470 (KMEM: cards, then device/budget/free[/givable] - `w = (len(f)-2)//n` = 4 with givable). The server-side macOS consumption is the sibling branch's (report open question 1: its `ram_available_bytes()` is /proc-based) - disclosed, and the plan's step 3 is the engine side, which is done |
| 4 | tests: CPU test of the Metal arithmetic; compile check of the Metal path where the tree allows on Linux | done (bd93eb4123): `engines/qfn/metal/tests/ctx_check_test.cpp` (26 checks, the arena_budget_test pattern) + the macos.yml qfn-metal CPU-tests step runs it (:179-183, verified) + the two gpuless-ci.md rows updated (their line cites :128-183 / :179-183 verified against the file). **Re-run here**: `g++ -std=c++20 -Wall -Wextra -Werror -O1` build + run - 26/26 ok, rc 0. **Compile check re-run here**: the coder's scratch TU (scratch/metal-ctx-check-1311/blockcheck.cpp - the step-2 block and step-3 lambda extracted verbatim from generate.cpp against the real ctx_check.h with a stubbed seam) rebuilt -Werror clean and run: it prints the warning line and both gauge lines in the server's parse shapes; the extraction is current at HEAD (the WARNING format string matches generate.cpp:12517-12523). What Linux cannot check - `window.cpp`'s `ctx_figures` plumbing and the real `kv_cell_bytes()` - needs the Mac toolchain and is the qfn-metal CI job's and the manager's (disclosed); the plan's "where the tree allows" is satisfied |
| CHANGELOG bullet (1.3.11) | done (7e3ba3cca8) - under "### Saguaro 1.3.11 (unreleased)" (CHANGELOG.md:22), before the 1.3.9 section, no names |
| REPORT + "Rules checked" | done (c493cdfd4e) - REPORT-metal-ctx-check-1311.md carries both, the Rules section at :178-199 |

No required item is missing or "deferred" by the coder. No test was changed from "answered" to "refused/fails" and
no assertion weakened: the diff touches no existing test file; macos.yml only adds a second CPU-test run beside the
first; the new test only adds checks.

## The brief's other checks

- **Feature OFF unchanged (byte-identical paths)**: every C++ edit is inside `#if defined(SAGUARO_GPU_METAL)`
  guards - the seam include at generate.cpp:3-10 sits inside the file's existing Metal guard, the load block at
  :12495-12528, the gauge lambda at :17000-17041, and `kmem_note`'s early `metal_kv_note(); return;` at
  :17039-17042 - or the change is a new file (ctx_check.h, ctx_check_test.cpp). Non-Metal builds see zero source
  change. On Metal the K/V data path (`kv_room`/`kv_resize`/`add_slots`) is untouched (diff-verified), so behaviour
  with the check "off" - there is no switch; it is a warning at load - cannot regress.
- **Locks**: none introduced. `window_ctx_figures` follows the read-only `window_vram_parts` pattern (window.cpp:
  3702-3706: no `Window::Use`, no lock - `Use` is a current-slot pointer swap, window.cpp:218-229, not a lock),
  called from the same serve-loop thread as the `kmem_note` sites it rides. No nested acquire anywhere in the diff.
- **Threads / stdout interleaving**: each gauge line is one `fwrite` + `fflush` (generate.cpp:17024-17025 HMEM,
  :17035-17036 KMEM) - the file's existing "one write: other threads print lines too" pattern (:17069). The
  warning/guaranteed lines are single `fprintf(stderr, ...)` calls, as the neighbouring load lines are.
- **Generated file**: `serve/qfn_engine.py` untouched (not in the diff). The never-hand-edit rule is moot in this
  tree, and the report says so accurately: the file's own header says "This file is the source: edit it directly"
  (serve/qfn_engine.py:3) and `tools/saguaro/extract_qfn_engine.py` does not exist here (verified). Its HMEM/KMEM
  parsers are unchanged and match the new lines (above).
- **Tests really exercise the change**: ctx_check_test exercises exactly the arithmetic generate.cpp consumes (the
  boundary `<=`, the round-down of `ctx_fits`, the room clamp at the floor, the unchecked shapes, HMEM's whole ==
  the check's need), and the scratch TU exercises the real generate.cpp blocks. The coder's three negative controls
  (fits `<=`->`<`, round-down->up, clamp removed) are present under scratch/metal-ctx-check-1311/negctl/ and their
  .out files end in FAILURES with the check counts the report claims (3 and 1); the perturbed header copy was
  restored afterwards, so the scratch tree does not contradict HEAD.
- **No paths outside the repo, no secrets**: the diff's only new paths are inside the repo; the one cross-directory
  reference is the relative include `"../../metal/src/engine/ctx_check.h"` (generate.cpp:5), inside the Metal
  guard. No tokens, no absolute paths, no user data.
- **Commits**: one per numbered step + the CHANGELOG + the REPORT; per-commit stats show the named-files-only
  discipline (the step-2/step-3 split of generate.cpp's hunks: 3b0a459075 +36, a5374e95e5 +42). No
  Co-Authored-By / Claude-Session / Assisted-by lines in any of the six (verified in the log).

## Findings (nits only - nothing blocking)

- **NIT-1** - `engines/qfn/metal/src/engine/ctx_check.h:80`: the file has no trailing newline (verified: the last
  byte is the `e` of `strata::metal_engine`). The house has fixed exactly this before (the p40 review's NIT-1);
  a one-byte follow-up, optional.
- **NIT-2** - `engines/qfn/metal/src/engine/ctx_check.h:69`: the `per_slot > 0 ? ... : f.max_context` else-arm is
  dead - the `checked` gate (`f.slots > 0 && f.per_cell > 0`, :60) guarantees `per_slot > 0`. Harmless.
- **NIT-3** - a cosmetic boundary inconsistency: `need` is computed from `f.cells`, the window's `max_cells_`
  (window.cpp:3462), which `Window::init` rounds UP from the configured context - `(max_cells + 64) / 4 * 4 + 64`
  (window.cpp:764-765; for --max-context 1048704 the window's cells are 1048832) - while `ctx_fits` is capped at
  `f.max_context` = `o.max_context` (ctx_check.h:69). In a room that holds exactly `max_context` cells the warning
  would print "not guaranteed" while reporting `ctx_fits` == the configured context. Sub-0.02% of the need
  (128 cells of 1048704 per slot); no action needed. Related: ctx_check_test.cpp:31's comment calls 1048704 "the
  window's max_cells" - the engine's real `max_cells_` for that configuration is 1048832; the test pins the
  arithmetic, not the engine's rounding, which is fine, but the comment idealises it.
- **NIT-4** - report trivia: REPORT says ctx_check.h is "79 lines" (it is 80 - the count likely predates the
  missing final newline, NIT-1). Everything else I spot-checked in the report's citations was exact (the
  generate.cpp call sites, the expert_source.cpp:473-482 range, window.cpp:3461/:3689, macos.yml/gpuless-ci.md's
  new line refs).

## For the manager

The report's 4-item GPU/real-box list stands complete and I add nothing to it: (1) the Mac Metal build via the
qfn-metal CI job + a real `saguaro-qfn --help`; (2) the Mac load A/B at 2 x 1M (the warning with 30.4 GB against
the box's room, the HMEM/KMEM lines on stdout, the guaranteed line on a roomy box); (3) ctx_check_test through CI;
(4) the optional long-context run. What this review ran, all CPU-only: ctx_check_test (26/26, rc 0) and the
scratch-TU compile check (-Werror clean, prints the warning + both gauge lines). The open questions in the report
(the context bar branch's /proc-based room read, the 1.3.10 merge's inert CUDA/HIP block and its macOS commit-0
read, KMEM's Metal semantics, the serve-only placement) are disclosed and none is a plan item.

Rules checked: RULE-context-wins-over-caches (the change refuses nothing - a warning and gauges only; the K/V data
path is untouched; plans/arch-next/SPEC-saguaro.md and tools/review_lint.py do not exist in this tree, so there are
no SPEC rule ids to cite)