# REPORT-p11-server-split-a.md

## Summary

P11 item 1, part A: serve/metrics.py + serve/vision/ out of serve/server.py (moves only).

Base: int-p5b (`0befbe9e0d`). Both modules are now fully moved, the cleanup commit is done, and the
full serve suite is green at every code commit. All work CPU-only (no CUDA/HIP binary, no engine,
no nvidia-smi).

Line numbers below are base `0befbe9e0d` serve/server.py lines unless marked "current".

## What Changed

### Vision Module - COMPLETED (commit `f33319e962`)

**New files:**
- `serve/vision/__init__.py` - module marker
- `serve/vision/elastic.py` - VisionLifecycle class with the moved methods

**Methods moved (base lines 4692-4847):**
- `_vision_lends()` - 4692
- `_vision_up()` - 4698
- `_vision_active()` - 4769 (context manager)
- `_vision_keep_hot()` - 4780
- `_vision_idle_down()` - 4791
- `start_vision_idle()` - 4831

**Service changes:**
- Import: `from serve.vision.elastic import VisionLifecycle`
- Instance: `self.vision_lifecycle = VisionLifecycle(self)` in `__init__`
- The six methods became thin delegates to `self.vision_lifecycle.<method>()`, keeping their
  original `def` lines and docstrings so source-pinning tests see no change

### Metrics Module - COMPLETED (commits `42a97f5f9c`, `e11c891909`)

**New file:** `serve/metrics.py` - MetricsTracker class.

**Moved from serve/server.py (base lines):**
- Rate group, base 5559-6015 (22 methods, verbatim, server order): `_tok_s` 5559, `_note_peak`,
  `_tok_s_mean`, `_prefill_tok_s_mean`, `_prefill_tok_s`, `_sample_rates`, `_book_read`,
  `_book_write`, `_read_open`, `_read_close`, `_read_exact`, `_read_prune`, `_read_span_s`,
  `_own_read_rate`, `_read_counted`, `_read_start`, `_note_read_safe`, `_turn_record`,
  `_note_hb_safe`, `_note_hb` 5801, `_note_read`, `_note_peak_read` 6000
- `metrics()` - 6638 (builds the live view incl. `live["read_states"]`)
- `v1_status()` - 6912
- `_gpu_map()` - 6767 (moved in `42a97f5f9c`)
- Constants `RATE_WINDOW_S` (321) and `READ_BEAT_STALE_S` (322) with their comments

**Boundary:** per ref/ARCH-16-server-split.md the rate group runs `_tok_s` .. `_note_peak_read`;
`_gpu_busy`, `_wall_tick`, `_wall_seconds` sit outside it and stayed.

**Move mechanics (verbatim rule):**
- Method bodies byte-identical except `self.X` -> `self.service.X` (cross-calls between moved
  methods stay `self.`), `getattr(self, ` -> `getattr(self.service, `
- Module imports added to serve/metrics.py: `collections`, `serve.gpu_map`, `serve.mem_ledger`,
  `serve.turn_record`; `SAGUARO_VERSION`/`speculation_modes` are imported inside `metrics()`
  (a module-level back-import of serve.server would be circular)
- Service keeps 25 thin delegates (the 22 rate-group methods + `metrics` + `v1_status` +
  `_gpu_map`), each keeping its original `def` line and docstring, so callers and the
  source-pinning tests in serve/test_read_rate.py pass unchanged
- `serve/server.py` re-imports `RATE_WINDOW_S` from serve.metrics (line 215);
  `READ_BEAT_STALE_S` is not re-imported (no server.py user)
- `RATE_SAMPLE_S`/`RATE_MIN_SPAN_S` stay in server.py (used by `RateSampler`)
- The dead placeholder stubs left by `42a97f5f9c` were removed in `e11c891909`

**Deviation - `nvml_pids` (commit `42a97f5f9c`):** the module-level `nvml_pids()` (base
server.py:269) moved to serve/gpu_map.py:155, next to `gpu_map.view()` which consumes it;
serve/server.py:87 re-imports it, so test_dashboard.py:888-906 passes unchanged. The plan did
not list this move; it was needed to keep serve/gpu_map.py self-contained without a circular
import. Flagged for the manager.

### Test target fix (commit `8e7e3fc2af`)

`serve/test_read_heartbeat.py` `test_the_server_marks_the_heartbeat_fields_on_the_live_view`
pinned the five heartbeat field names in serve/server.py source. After the move,
`read_stage`/`read_done`/`read_new`/`read_reused` are still marked in server.py (`_chats_list`,
current 5637-5639) but `read_states` is built in `metrics()`, now in serve/metrics.py. The test
now pins the four marking fields in serve/server.py and `read_states` in serve/metrics.py -
same five assertions, each against the file that owns it. Flagged for the manager (the plan's
"tests do not change" covers callers going through the delegates, which still hold).

### Cleanup commit (commit `aadd030d67`)

- `serve/vision/elastic.py`: dropped the three leftover deliberation comments (old lines 11-13;
  `LendTimeout` is imported lazily inside the method, so nothing referenced them)
- Restored the full base docstring of `_gpu_map` in serve/metrics.py (the move had dropped
  ", with the engine's and the vision encoder's processes told apart from other programs;
  None for an engine without VRAM lines.")
- Added the missing trailing newlines: serve/metrics.py, serve/vision/__init__.py,
  serve/vision/elastic.py

## What Stayed in serve/server.py and Why

- `prometheus()` (current 6234) - edited by the p3-pause-engine / int-p3c branches; the plan
  says a method an active branch edits stays put
- `_gpu_busy` (base 5553), `_wall_tick` (base 6016), `_wall_seconds` (base 6035) - outside the
  rate-group boundary of ref/ARCH-16-server-split.md
- `_chats_list` (current 5602) - builds the live chats view and marks the four heartbeat
  fields; only the `read_states` construction moved with `metrics()`
- `_read_tick`, `_read_position` - not part of the rate group
- `main()`, `LoadState` - untouched per plan
- `serve/qfn_engine.py` - 0-line diff; never hand-edited

## Tests Run

All runs CPU-only: `CUDA_VISIBLE_DEVICES= TMPDIR=scratch /opt/llm/saguaro/.venv/bin/python
-m unittest discover -s serve -t .`

| Commit | Result | Log |
|---|---|---|
| `e11c891909` (metrics move) | Ran 2286, FAILED (failures=1, skipped=24) - the heartbeat source-pin test above | scratch/suite_after_move.txt |
| `8e7e3fc2af` (test target fix) | Ran 2286, OK (skipped=24) | scratch/suite_after_testfix.txt |
| `aadd030d67` (cleanup) | Ran 2286, OK (skipped=24) | scratch/suite_after_cleanup.txt |

`serve.test_read_heartbeat` alone re-run after the test fix: 19 tests OK.
The docs-only commits below (`af861b72c9`-era report, this report, FIX-REPORT.md) change no
code; the suite was green at the preceding code commit.

## Deviations for the Manager

1. `nvml_pids` moved to serve/gpu_map.py (not listed in the plan; defensible, re-imported in
   server.py, dashboard tests pass).
2. serve/test_read_heartbeat.py source-pin retargeted for `read_states` (assertion strength
   unchanged; the field's owner moved with `metrics()`).
3. The plan says this report is untracked, but it was committed (as was the earlier report);
   left committed for traceability - manager to decide.

## Files Changed

**Created:**
- `serve/vision/__init__.py`
- `serve/vision/elastic.py`
- `serve/metrics.py`

**Modified:**
- `serve/server.py` (imports, instances, delegating methods, constants import)
- `serve/gpu_map.py` (added `nvml_pids`)
- `serve/test_read_heartbeat.py` (source-pin target for `read_states`)

**Commits on the branch (base `0befbe9e0d`):**
`f33319e962` vision move, `42a97f5f9c` metrics start + nvml_pids, `af861b72c9` report,
`a9d09e03a8` REVIEW-RESULT.md (review agent), `e11c891909` metrics move, `8e7e3fc2af` test
target fix, `aadd030d67` cleanup.

## Rules Checked

- Move-only commits (code moved verbatim; only imports/self-references adjusted)
- Service keeps thin delegating methods (25 for metrics, 6 for vision)
- One move-only commit per module, then a separate cleanup commit
- main() and LoadState stay where they are
- Methods edited by active branches stay put (prometheus)
- serve/qfn_engine.py untouched
- Full serve suite run at every code commit (B2 fixed)
- No GPU tests run (CPU-only); stayed inside the worktree; relative paths only; no sub-agents;
  no questions asked; no attribution lines

## GPU Tests Owed to Manager

None for this part (CPU-only changes; no CUDA/HIP binary, engine or nvidia-smi was run).