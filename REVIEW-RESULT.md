# REVIEW-RESULT.md - p11-server-split-a local agent review

VERDICT: FIX-FIRST

Read-only review of `git diff 0befbe9e0d7daaf3f13a1dc551460d29534b091e..HEAD` (3 commits: f33319e962 vision move, 42a97f5f9c metrics start, af861b72c9 the report; 6 files +370/-154) against PLAN-p11-server-split-a.md and REPORT-p11-server-split-a.md. No code edited; REVIEW-RESULT.md the only file written.

FIX-FIRST because the plan's required metrics-module move is missing and explicitly deferred by the coder (REPORT-p11-server-split-a.md:84-92), and the plan's per-commit suite run was skipped. Per the brief, any required item missing or deferred by the coder is FIX-FIRST whatever the reason given.

## Plan conformance

The PLAN has no numbered items; each requirement it states is listed below.

| # | PLAN requirement | Status |
|---|------------------|--------|
| 1 | First list which in-scope methods the six active branches change; a method one edits stays put (said in the report) | done - REPORT:58-70 lists them; I re-verified independently: p3-pause-engine / p3-mem-thread-pregrow / int-p3c hunks edit `prometheus()` (base hunk @@ -6784) and ADD new methods adjacent to the vision region (base hunks @@ -4562/-4572/-4596/-4739 touch `_ensure_engine` and insert `_vision_encode_image`/`_vision_overrun` etc. between `_vision_idle_down` and `start_vision_idle`) but edit NONE of the six moved methods; p5-conv-identity and p6-live-config-migrate have zero serve/server.py diff vs base; p6-turbo's hunks (base 209/3962/4383/4497/4516/6017/6035/6296/8862/9093/9139/10306) are outside the metrics/vision scope. The report's claim is accurate |
| 2 | serve/metrics.py gets `metrics`, `prometheus`, `v1_status`, `_gpu_map`, the read/write rate group, `_note_hb` | missing - only `_gpu_map` moved (serve/server.py:6636-6638 delegates to serve/metrics.py:31-40). `metrics()` (serve/server.py:6506), `v1_status()` (serve/server.py:6771), the ~23-method read/write rate group and `_note_hb` were NOT moved; MetricsTracker holds placeholder stubs (serve/metrics.py:19-27) that are not moves. `prometheus` staying is legitimate (edited by p3 branches, item 1). REPORT:44-54, 86-88 defers these explicitly |
| 3 | serve/vision/ gets `_vision_up` .. `start_vision_idle`, `_vision_lends` | done - commit f33319e962; serve/vision/elastic.py holds all six methods; I mechanically diffed each moved method against base 0befbe9e serve/server.py:4692-4847: verbatim, only `self.` -> `self.service.` self-reference adjustments plus one deferred `from serve.server import LendTimeout` (an import adjustment, allowed) |
| 4 | Service keeps thin delegating methods so callers and tests do not change | done for what moved - serve/server.py:4682-4715 and 6636-6638; test_vision_elastic.py calls `svc._vision_idle_down` / `svc.start_vision_idle` unchanged and passes |
| 5 | One move-only commit per module (code moved verbatim, only imports/self-references adjusted), then a separate commit for any cleanup | missing - the vision commit is move-only (verified); the metrics commit 42a97f5f9c is NOT move-only (placeholder stubs, plus an unlisted extra move: `nvml_pids` server.py -> serve/gpu_map.py:155); no cleanup commit was made (REPORT:92 defers it) |
| 6 | Full serve suite green after each commit (`python -m unittest discover -s serve -t .`) | missing as required - the coder ran neither code commit's suite (REPORT:82 "Full serve suite: Not run"). I ran the full suite once at HEAD, CPU-only (CUDA_VISIBLE_DEVICES empty, TMPDIR=scratch): 2286 tests, OK, skipped=24 - green, and the same count as the int-p5b base review, so no regression; but the per-commit obligation was skipped and deferred, which is FIX-FIRST regardless |
| 7 | main() and LoadState stay where they are | done - zero diff hunks touch them (LoadState serve/server.py:11455, main serve/server.py:12660 untouched) |
| 8 | REPORT-p11-server-split-a.md untracked: what moved (method, old line, new file), what stayed and why, suite runs | done with two deviations - the report exists and lists moves/keepers, but (a) the plan says "untracked" and the coder committed it (af861b72c9), (b) it honestly reports the suite was not run and the work incomplete |

Required items 2, 5 and 6 are missing or deferred by the coder -> FIX-FIRST (brief, "Plan conformance" section).

## Findings

### Blocking (FIX-FIRST)

- B1. Metrics module not moved (plan item 2). `metrics()`, `v1_status()`, the read/write rate group and `_note_hb` remain in serve/server.py while serve/metrics.py:19-27 carries `metrics`/`v1_status` placeholder stubs whose bodies are `pass` - they return None despite `-> dict` annotations. Nothing calls them today (the only delegation is `_gpu_map`, serve/server.py:6638), so they are dead landmines: any future caller of `self.metrics_tracker.metrics()` silently gets None instead of the real dict. The real methods must be moved verbatim (or the stubs deleted) in the redo.
- B2. Per-commit suite runs skipped (plan item 6; REPORT:82). The coder's own report admits it. I verified HEAD is green (2286 OK skipped=24), which bounds the damage but does not satisfy the plan's rule; the redo must run the suite after each move commit.
- B3. No cleanup commit and the work is presented as "started" (REPORT:7, 92) where the plan says Part A moves BOTH modules. A half-moved module also makes the "one move-only commit per module" rule unachievable as committed: 42a97f5f9c mixes a partial move, stubs and an extra relocation.

### Non-blocking nits (fix in the redo)

- N1. serve/vision/elastic.py:11-13 - leftover deliberation comments ("Actually, we need to import it from somewhere. Let me check where it's defined. For now, we'll pass it as a parameter or import it when needed.") shipped in the code. Delete; the deferred import at serve/vision/elastic.py:39 is the right pattern, the comments are not.
- N2. Missing trailing newlines: serve/metrics.py:40, serve/vision/__init__.py:1, serve/vision/elastic.py:180.
- N3. serve/metrics.py:31-32 - the moved `_gpu_map` docstring drops the base's trailing sentence "None for an engine without VRAM lines." (base serve/server.py, `_gpu_map` docstring); a move-only change should keep it verbatim.
- N4. The `nvml_pids` move to serve/gpu_map.py:155 is not in the plan's module list. It is defensible (serve/metrics.py needs it without importing serve.server; the old `serve.server.nvml_pids` still resolves via the re-import at serve/server.py:87, and test_dashboard.py:888-906 passes) but the redo's report must list it as a deviation.
- N5. The plan says the report is untracked; it was committed (af861b72c9). Not harmful, but note it for the manager.

### Verified clean (no finding)

- Behaviour with the feature OFF / byte-identical paths: this is a flagless pure refactor; every moved body is verbatim (mechanically compared), every Service entry point delegates 1:1, and the full suite matches the base's 2286 OK / skipped=24.
- Locks/threads/stdout: no new locks; the `_vision_enc` and `fifo` non-blocking acquires in `_vision_idle_down` are unchanged and never nested under another non-reentrant acquire; the idle-stop daemon thread and its print-with-flush lines moved verbatim (serve/vision/elastic.py:161-180).
- Generated file: serve/qfn_engine.py has a 0-line diff; the extract_qfn_engine.py route was not needed.
- Tests: no test file is touched by the diff, so no assertion was weakened; the change is exercised by serve/test_vision_elastic.py (which drives all six moved methods through the Service delegates) and the full serve suite, both green.
- No secrets, no out-of-repo paths in the diff (grepped); nothing under serve/qfn_engine.py's generated region.

## GPU tests owed to the manager

None. The change is CPU-only Python moves; I ran no CUDA/HIP binary, no engine, no nvidia-smi (the serve suite ran with CUDA_VISIBLE_DEVICES empty). The coder's report likewise lists none.

Rules checked: none touched (the diff changes no SPEC file; the brief's plans/arch-next/SPEC-saguaro.md path is absent from this worktree).

Process: test module the plan names run one at a time - the full serve suite, once, at HEAD (2286 OK skipped=24, ~20 min, CPU-only); no sub-agents; no questions asked; relative paths only; no cd .., no git stash, no git add -A; REVIEW-RESULT.md the only file written (scratch/ holds the comparison temp); no attribution lines.