# FIX-REPORT.md

Fix pass for the local-agent review (REVIEW-RESULT.md, commit `a9d09e03a8`) on branch
`saguaro/q1-p11-server-split-a`, base `0befbe9e0d`. Every FIX-FIRST finding and every nit is
addressed below; each fix is its own commit.

## FIX-FIRST findings

### B1 - metrics module move missing, dead placeholder stubs

**Fixed** - commit `e11c891909` ("move metrics, v1_status and the read/write rate group to
serve/metrics.py").

- Moved verbatim into `serve/metrics.py`: the 22-method read/write rate group (base
  server.py 5559-6015, `_tok_s` .. `_note_peak_read`, incl. `_note_hb`), `metrics()` (6638),
  `v1_status()` (6912), and the constants `RATE_WINDOW_S` (321) / `READ_BEAT_STALE_S` (322).
  Boundary per ref/ARCH-16-server-split.md; `_gpu_busy`, `_wall_tick`, `_wall_seconds` stay.
- The dead placeholder stubs from `42a97f5f9c` were removed in the same commit.
- Method bodies are byte-identical except `self.X` -> `self.service.X` /
  `getattr(self, ` -> `getattr(self.service, ` (cross-calls between moved methods stay
  `self.`); `SAGUARO_VERSION`/`speculation_modes` imported inside `metrics()` to avoid a
  circular back-import.
- Service keeps 25 thin delegates (original `def` lines and docstrings), so callers and the
  source-pinning tests in serve/test_read_rate.py pass unchanged; `RATE_WINDOW_S` is
  re-imported in server.py:215 (RateSampler uses it there), `READ_BEAT_STALE_S` is not
  (no server.py user).
- Verified mechanically (scratch/verify_move.py): all 25 methods present and callable on both
  Service (delegate) and MetricsTracker, bodies gone from server.py, 26 server.py hunks
  (import + constants + 25 method bodies), nothing else touched.

### B2 - per-commit full-serve-suite runs skipped

**Fixed** - the full serve suite (`CUDA_VISIBLE_DEVICES= TMPDIR=scratch ... -m unittest
discover -s serve -t .`) was run at every code commit of this fix pass:

| Commit | Result | Log |
|---|---|---|
| `e11c891909` | Ran 2286, FAILED (failures=1, skipped=24) | scratch/suite_after_move.txt |
| `8e7e3fc2af` | Ran 2286, OK (skipped=24) | scratch/suite_after_testfix.txt |
| `aadd030d67` | Ran 2286, OK (skipped=24) | scratch/suite_after_cleanup.txt |

The single failure at `e11c891909` was `serve/test_read_heartbeat.py`'s source-pin test
(see "Additional change" below) - a file-location pin, not a behaviour change; fixed in
`8e7e3fc2af`. The docs-only commits change no code; the suite was green at the preceding
code commit.

### B3 - no cleanup commit, module left half-moved

**Fixed** - the module is now fully moved (B1), and the cleanup commit exists: `aadd030d67`
("cleanup: drop leftover deliberation comments, restore the _gpu_map docstring, add the
missing trailing newlines").

## Nits

### N1 - leftover deliberation comments (serve/vision/elastic.py:11-13)

**Fixed** in `aadd030d67`. The comments claimed LendTimeout handling that the code does not
use (it is imported lazily inside the method at elastic.py:35), so they were pure leftovers.

### N2 - missing trailing newlines

**Fixed** in `aadd030d67`: serve/metrics.py (EOF), serve/vision/__init__.py (line 1),
serve/vision/elastic.py (EOF). Verified with `od -c`.

### N3 - _gpu_map docstring drops a base sentence

**Fixed** in `aadd030d67`: restored the full base docstring (", with the engine's and the
vision encoder's processes told apart from other programs; None for an engine without VRAM
lines.") in serve/metrics.py.

### N4 - nvml_pids -> serve/gpu_map.py is an unlisted deviation

**Addressed, move kept.** Documented as deviation 1 in REPORT-p11-server-split-a.md for the
manager: the move sits `nvml_pids()` next to `gpu_map.view()` which consumes it, avoids a
circular import, and serve/server.py:87 re-imports it so test_dashboard.py:888-906 passes
unchanged. No code change was needed.

### N5 - plan says the report is untracked but it was committed

**Addressed, left committed.** Documented as deviation 3 in REPORT-p11-server-split-a.md;
the manager decides whether to keep the report tracked. (This FIX-REPORT.md is likewise a
committed document, per the fix task's instruction to write and commit it.)

## Additional change (disclosed)

`serve/test_read_heartbeat.py` `test_the_server_marks_the_heartbeat_fields_on_the_live_view`
pinned five heartbeat field names in serve/server.py source. After the B1 move, four
(`read_stage`, `read_done`, `read_new`, `read_reused`) are still marked in server.py
(`_chats_list`), but `read_states` is built in `metrics()`, now in serve/metrics.py - the
test failed at `e11c891909` purely on location. Commit `8e7e3fc2af` retargets that one
assertion to serve/metrics.py; the other four stay pinned in server.py. Assertion strength
is unchanged (same five quoted fields, each against the file that owns it). Documented as
deviation 2 in the plan report.

## GPU tests left to the manager

None. Every change in this pass is CPU-only: no CUDA/HIP binary, no engine load, no
nvidia-smi was run. The full serve suite (2286 tests) was run CPU-only at every code commit
and is green.

## Rules compliance

Stayed inside the worktree; relative paths only (the one absolute path is the venv python
`/opt/llm/saguaro/.venv/bin/python`); temp files and suite logs only under scratch/; no
`cd`, no `git stash`, no `pkill -f`/`pgrep -f`; no sub-agents; no questions asked;
serve/qfn_engine.py has a 0-line diff and was never hand-edited; `git add` named paths only;
no Co-Authored-By / Claude-Session / Assisted-by lines in any commit.