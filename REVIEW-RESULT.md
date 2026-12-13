# REVIEW-RESULT - ckpt-reuse-workload

**Verdict: MERGE-WITH-NITS**

Reviewed `git diff cde67168cba1de508992100b75664a22f5af2f84..HEAD` (3 commits, 4 files, +1482/-0:
`scratch/ckpt-reuse/NOTES-firing-conditions.md`, `tools/qwen4/ckpt_reuse_bench.py`,
`tools/qwen4/test_ckpt_reuse_bench.py`, `REPORT-ckpt-reuse-workload.md`) read-only against
PLAN-ckpt-reuse-workload.md and REPORT-ckpt-reuse-workload.md. No code edited. The one MEDIUM finding
is a log-capture assumption the manager must confirm before reading two of the A/B's four figures; it
does not touch the figures that answer the plan's question, and the code itself is correct.

## Clean checks (what I verified, with file:line)

1. **Feature OFF unchanged.** The diff is additions-only (`git diff --name-status`: four `A`, no
   `M`/`R`/`D`). No engine or serve code touched; the switch's own read site
   (`engines/qfn/src/core/session_dir.cpp:142`) and every path it gates are as they were. The bench is
   a client + log reader: with it unused, nothing changes.
2. **Generated file rule.** `serve/qfn_engine.py` and `serve/server.py` are not in the diff - the
   source+generator rule is moot, satisfied.
3. **The firing-conditions analysis is accurate.** Every cited line I spot-checked resolves as claimed:
   the switch read `session_dir.cpp:142`; the byte-compare/reuse lambda `session_log.cpp:660-679`
   (previous-commit live-state lookup at :661), the gate `session_log.cpp:691`
   (`reuse && log.checkpoint_live_reuse && kCkState`), append-pass-only via `reuse=have` (the extend
   path `session_dir.cpp:636-660`, `place` at `session_log.cpp:691`/`:734`); the 120 s write-behind
   `generate.cpp:19504` + env override `session_dir.cpp:145-148`; the delta drop
   `session_dir.cpp:608-627` (`it->due > now && (!only_deltas || it->turn->delta())`) called from
   `TurnHold::begin` `generate.cpp:13028-13031`; the rebase `generate.cpp:13226-13244` +
   `session_dir.cpp:636-642`; the deepest pick `session_dir.cpp:675` +
   `conversation_file.cpp:1266-1268`; `turn_at` `generate.cpp:26812-26816`; the ckpt_use count
   `generate.cpp:12835-12843`; `SAGUARO_CKPT_SPREAD` default off
   `engines/qfn/include/strata/core/conversation_cache.hpp:75-81`; the pinning C++ test
   `session_log_test.cpp:302-332`; the ~118 MB state figure in `docs/SETTINGS.md` (the
   `SAGUARO_CKPT_LIVE_REUSE` entry). The plan's five candidates are answered consistently from these
   lines (pending save = the breaker; eviction and resume-after-N-s not; stripped thinking yes; gap
   length decided against the delay), and the "ckpt_use counts takes-over, not save-side reuse"
   reading of the 12-12 A/B's 0 follows from `generate.cpp:12837`.
4. **The parsers match the emitting printf formats** (each regex checked against the format string in
   this tree): `CKPT_USE_RE` vs `generate.cpp:12837-12843`; `TURN_SAVE_RE` vs `session_dir.cpp:697-703`
   incl. the `(whole capture)` suffix; `TURN_SAVE_BAD_RE` vs `session_dir.cpp:585`/`:594`/`:664`/`:713`;
   `APPENDED_RE` vs `session_dir.cpp:751-753`; `RDONE_RE` vs `generate.cpp:27385`/`:28228`; `BRA_RE` vs
   `generate.cpp:18497`/`:21664`/`:22520` (optional `stage_ms` correctly not required; the `BRA <slot> 0`
   refusal shapes do not match - pinned by the test); `PP_RE` vs `generate.cpp:14160`/`:25918`/`:25998`/
   `:27315` incl. the old four-field shape; `SESS_EVENT_RE` vs the INFO-prefixed lines
   (`generate.cpp:13655`/`:20763`/`:23406`/`:25153`/`:25522`/`:25533`/`:25606`, and the event callback's
   prefix at `generate.cpp:19497` + `session_dir.cpp:1278-1280`); the three human-line regexes vs
   `serve/qfn_engine.py:851-863`.
5. **Tests really exercise the change, and pass.** The plan names the log-parser unit module; I ran it
   one at a time, CPU-only (`CUDA_VISIBLE_DEVICES=` empty, no GPU, no engine, no nvidia-smi):
   `tools.qwen4.test_ckpt_reuse_bench` - **17/17 OK** (0.065 s), reproducing the report's count.
   Coverage as claimed: each parser on its exact shape + a variant + junk; both scans over a multi-line
   sample; the pure halves (nearest-rank percentiles, seeded gap schedule determinism/bounds, filler/
   system builders, URL completion, `folder_bytes`); the dry run rc 0; the bad-shape rc 2 exits refused
   before any HTTP; the report build/print; a `--report-only` round trip. The tests write only under
   `scratch/ckpt-reuse/` and remove it (`test_ckpt_reuse_bench.py:296-309`, `:337-355`).
6. **Locks / threads / stdout.** The tool takes no locks (nothing to nest); per-conversation threads
   append to the shared `requests` list (`ckpt_reuse_bench.py:265`) - atomic under CPython; the
   per-request progress print (`:719-723`) is one flushed line per call, cross-thread interleaving
   there is cosmetic. The stream's first-content TTFT uses a per-call cell (`:184`, `:208-209`) - no
   sharing. No engine-side code, so no new C++ locks or threads.
7. **No paths outside the repo at runtime; no secrets.** The tool touches only user-supplied paths
   (`--url`, `--engine-log`, `--serve-log`, `--sessions-dir`, `--out`, `--requests`,
   `--api-key-file`); the `/opt/llm` mentions in the new files are documentation only (the house venv
   interpreter and "the manager runs this" instructions - the production log is named, never read, by
   this run and by the coder's). The API key is read from a file, sent only as a Bearer header
   (`ckpt_reuse_bench.py:182-183`, `:225-226`), never printed and never written to `--out` (the payload
   is `replay`+`report`, `:747`; the per-request record `:261-264` carries no key).
8. **Commits.** Three named-path commits, one per plan step (analysis / tool+tests / report); no
   attribution trailers (`git log` scanned); the recovered prior scripts stay uncommitted in the
   gitignored `scratch/ckpt-reuse/` as stated; the PLAN stays uncommitted per both documents.

## Findings by severity

### MEDIUM-1 - the log-routing assumption can silently zero two of the plan's four figures (tools/qwen4/ckpt_reuse_bench.py:335-345, :438-476, :479-502; REPORT §3-§4)

The bench reads the whole log files and assumes: `--engine-log` is a stderr+stdout mix (so the RDONE/
BRA/PP stdout lines - the "re-read tokens" figure - are in it, `ckpt_reuse_bench.py:47-48`, `:335-345`,
`:471-475`), and `--serve-log` carries the raw `INFO sess_event=` lines (`:349`, `:479-502`). In the
standard cardrun/serve wiring neither holds:

- The engine's stdout is a pipe into the server's pump, not a log file: `serve/server.py:1782-1783`
  (`stdout=subprocess.PIPE, stderr=self.log`); the engine log (`cfg["log"]`, moved to `out/engine.log`
  by `tools/card_tests/cardrun.py:218`, captured as the serve process's own stdout+stderr at
  `cardrun.py:466-469`) therefore carries only the engine's **stderr** - the ckpt_use / turn save /
  appended / dropped-skipped-failed lines (which is why those figures and the folder-growth figure are
  sound). RDONE/BRA/PP are routed into the request/slot queues instead (`serve/server.py:2011`,
  `serve/qfn_engine.py:1487-1493`; the in-tree pin itself feeds the BRA line through `slot_q`,
  `serve/test_read_rate.py:372-374`), so they land in neither log - `reread_tokens` would read 0 with
  no error.
- The raw `INFO sess_event=` lines are consumed by the server's session-note handler and re-emitted as
  human `[saguaro] sessions: ...` messages (`serve/qfn_engine.py:1403-1404`, `:1552-1554`), so
  `SESS_EVENT_RE` (and the `ckpt_use_why` / `turn_saved` / `restored` / `parked` breakdown) matches
  nothing in a cardrun `serve.log`. The three human-line counters (`HUMAN_*_RE`, `:354-356`) DO match
  those messages, so the prior-A/B-style counts survive.

Unaffected: the engine-side `ckpt_use` kind/sub counts, the turn-save MiB figures (the reuse's own
observable, `session_dir.cpp:697`), dropped/skipped/failed, appended, folder growth, and the
client-side TTFT p50/p90 - i.e. the figures the report's reading rules and the "if arm B shows no
growth" check order actually hinge on. The report already defers log verification to the manager
(§6.3, §7.1), but this specific routing assumption deserves its own confirmation: before reading
`re-read tokens` or the serve-side breakdown in the A/B, either point `--engine-log` at a true
stdout+stderr capture of the engine or capture the engine's stdout into it; a 0 there is not evidence
about the switch. (A zero-warning in `print_report`, or parsing RDONE/BRA from the streamed responses
the tool already receives, would make the tool self-checking - a follow-up, not owed by this plan.)
Uncertainty stated: I could not run the card stack (GPU), so this is from the wiring in this tree,
not from an observed run; if the manager's harness already merges the engine's stdout, the finding is
moot.

### LOW-1 - the plan's named test source was not used; fixtures are reconstructed (test_ckpt_reuse_bench.py:1-15; REPORT §7.1)

The plan says to unit-test the parser on lines copied from the production log; that log is outside the
worktree (and the run rules refuse it), so the fixtures are reconstructed from the printf format
strings - disclosed in the test's docstring and the report. I verified every fixture against the
current tree's format strings (clean check 4), so the parsers are right for THIS tree; what remains
unverified is the deployed engine's line shapes (an older build). The report's §6.3 production-log
pass settles it - keep it on the list. Note the same routing question applies to the production log:
if it is the engine's stderr log (as `cardrun.py:7-8`'s wording suggests), it never carried RDONE/
BRA/PP lines to copy in the first place.

### LOW-2 - the HTTP replay path has no test coverage (ckpt_reuse_bench.py:172-234, :239-286)

`stream_chat`, `run_replay` and `model_id` are exercised only by real runs; the unit tests cover the
parsers, the pure halves, the dry run and the pre-HTTP refusals. The plan asked only for the log
parser's unit tests, so this is in-scope-faithful, but the SSE parsing (`:189-217` - `data:` framing,
`[DONE]`, error chunks, content-only TTFT) is untested until the manager's first A/B run. A local
`http.server`-based fixture test would close it cheaply; not owed now.

### LOW-3 - nits (no action required)

- `stream_chat`'s `on_content` parameter is dead in the only caller (`ckpt_reuse_bench.py:260` passes
  a no-op; TTFT is measured internally at `:208-209`) - keep or drop, cosmetic.
- `--sessions-dir` growth (`:724-726`) can go negative when the folder cap or a compaction deletes
  files mid-run; it is printed as "exact" growth (`:594-595`) - a negative value there means deleted
  bytes, not a bug, but the label could say so.
- `--report-only` exits 1 when the RECORDED run had errors (`:755`) - defensible, but a re-reporting
  caller may read it as "this re-report failed".
- `human_turn_dropped` is collected (`:554-556`) but never printed (`:588-593`) - the one human figure
  the prior A/B's "went on" diagnosis needs is in the JSON only.

## GPU / manager list (unchanged from REPORT §6, plus the MEDIUM-1 check)

I ran nothing that touches a GPU: only the plan's named CPU test module (17 OK) and source reads - no
engine build, no engine binary, no nvidia-smi, nothing outside the worktree. Left to the manager, as
the report lists them: (1) the 2-arm A/B of §4 on the 2-slot host; (2) the `SAGUARO_TRACE` /
`--turns 6` leg if arm B shows no growth; (3) the read-only production-log parser pass. Add to (1):
confirm the log capture per MEDIUM-1 before reading `re-read tokens` or the serve-side `sess_event`
breakdown - the turn-save MiB growth and resume TTFT figures need no such confirmation.

REVIEW-RESULT.md is the only file written and committed; nothing else edited or committed; relative
paths only, no cd, no git stash, no sub-agents, no questions asked.