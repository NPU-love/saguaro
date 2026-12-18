VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT — p11-server-split-b (serve/admin.py + serve/auth.py out of serve/server.py)

Reviewed `git diff 0befbe9e0d7daaf3f13a1dc551460d29534b091e..HEAD` (4 commits: 375ef74063 pin,
53d6b8545f admin, 58f40cbe76 auth, 372c145790 report) against PLAN-p11-server-split-b.md,
ref/ARCH-16-server-split.md and REPORT-p11-server-split-b.md. Read-only review: no code edited.

## Verdict

**MERGE-WITH-NITS.** The split is faithful: a mechanical line-by-line comparison of both move commits
(server.py deletions vs the new module's additions, normalised for `self.`→`svc.` and the `svc`-first
thread/helper signatures) found every removed line accounted for, with only the intended signature
changes. No correctness bug found. The auth pin (serve/test_route_auth.py) was verified by this review
**before and after**: 8 OK on the extracted pre-move tree (commit 375ef74063's server.py, which is the
base's) and 8 OK on HEAD, the pin file byte-identical between the two (0-line diff). The full serve suite
on HEAD: **Ran 2294, OK, skipped=24, zero errors** (`scratch/review-serve-suite.log`) — stronger than the
coder's per-commit runs, whose only 2 errors are the two flakes REPORT-int-p5b.md:106 documents as known
(`test_load_crash…crash_page`, `test_starting…last_config`). Nits below; none blocks the merge.

## Findings

### High / medium

None. Specifically checked and clean:

- **Move-only fidelity.** Every deleted server.py body reappears in serve/admin.py / serve/auth.py with
  only `self.`→`svc.` and the `svc`-first signatures (serve/admin.py:49,143 thread spawns carry `svc`;
  serve/admin.py:308 `switch_model(svc, then)` replaces `self.switch_model(then)`, which delegates back to
  the same function — behaviour identical). Delegation signatures and defaults kept
  (serve/server.py:5107 `delete_model`, 5068 `model_settings`, 4496 `_note_priority_cap`).
- **Security behaviour identical.** `_authorized` (serve/server.py:9876) keeps the `_auth_key` reset, the
  no-key-set pass and the ERR-3 refusal, now via `auth.check_key` (serve/auth.py:27 — same
  Bearer/x-api-key parse, same constant-time compare, returns the winning entry); `_response_owner`
  (serve/server.py:9889 → serve/auth.py:41) keeps "public"-with-no-key / sha256-of-presented-key,
  including the empty-key hash;   `_mapi_gate` (serve/server.py:9461) keeps its structure, the membership
  test is `auth.manage_local_only(ip)` over the same tuple (serve/auth.py:56); CSRF order (do_POST's
  foreign-Origin after the key at serve/server.py:10267, do_DELETE's before it at serve/server.py:9988,
  OPTIONS keyless) unchanged. No `auth` name shadowing left in make_handler (the old local `auth`
  variables are gone; the only other local `auth`, serve/server.py:11572, is inside
  `make_loading_handler`'s own method, which never references the module).
- **Locks/threads/stdout.** `status_lock` is a plain `threading.Lock` (serve/server.py:4297) and is still
  acquired singly; `_reload`'s fifo→status_lock order is unchanged (serve/admin.py:64-66); FairLock stays
  (serve/server.py:447, per the plan). Every moved `print` keeps `flush=True` (16 in admin.py, 1 in
  auth.py — continuation lines checked), so stdout line interleaving is unchanged. No new locks, no new
  threads, no nested acquire.
- **Generated file.** serve/qfn_engine.py: 0-line diff, not in any commit's file list; no other generated
  file (wire/schema, docs/SETTINGS.md, tuning tables) touched — the diff is 5 files: the 2 new modules,
  server.py, the new test, the report.
- **No dead code owed.** After the moves server.py still uses `config_names` (serve/server.py:5055,12575),
  `hashlib`/`hmac` (serve/server.py:152,11574), and still defines `key_entries` (9120), `parse_allow`
  (9174), `priority_idle_seconds` (440), `PRIORITY_NAMES` (402) — the lazy reads at serve/admin.py:177,197
  and serve/auth.py:64 resolve; no import cycle (serve/models.py:41 puts tools/ on the path before
  admin.py:33's `import config_names`; serve/admin.py imports nothing from serve.server at module level).
  No test or tool calls a moved private helper by its old name (only comments — N1).
- **Tests really exercise the change.** serve/test_route_auth.py walks the served Handler over real HTTP
  (MockEngine, 127.0.0.1:0) across 72 route rows × 3 walks; the route table was cross-checked against the
  do_GET/do_POST/do_DELETE/do_OPTIONS blocks (serve/server.py:9864-10600) — every path the code answers
  appears, and the rows that would reach `nvidia-smi` (/api/catalog, via `gpu_free_bytes`-style paths —
  actually only called from `main()`, serve/server.py:12719) or side effects are pinned keyless-401-only
  or excluded, so the test adds no card path. No existing test changed (the diff touches no test file
  but the new one); no assertion weakened anywhere in the diff.
- **Paths/secrets.** Nothing outside the repo (all paths ROOT-relative); no secrets in the diff.

### Nits

- **N1 — stale comment references to the old homes** (behaviour-accurate but name methods Service no
  longer has): serve/server.py:12512 (`_restart_with()`), serve/models.py:626 and 838
  (`server._save_context`), serve/test_dashboard.py:476 and 516 (`_restart_with`, `Service._restart_with`).
  The functions live in serve/admin.py now. The report discloses only the test_dashboard ones. A later
  cleanup commit can re-point them; not worth a commit here.
- **N2 — the report's layering claim is slightly off.** REPORT says "layering one new warn-only edge
  (serve/admin.py:33 -> config_names, the serve/model_api.py:13 pattern)"; the lint
  (tools/lint/layering.py, re-run by this review: `scratch/review-layering.log`) reports edge *classes*
  ("server -> tools: 19"), not per-file edges, and that class pre-dates the move (serve/server.py:209
  already imported config_names). Warn-only, exit 0 — verified — but the claim overstates what the tool
  shows.
- **N3 — the once-rerun logs for the two suite flakes are not saved.** The report claims "18 OK + 24 OK"
  after each per-commit suite; scratch/ holds the three suite logs (baseline 2286 + 2 errors, admin 2294
  + 2, auth 2294 + 2 — the same two documented flakes, confirmed) but no rerun logs, and
  scratch/route-auth-run1.log is the *failed* first pin run (the /api/tokens body shape, since fixed).
  The end state is verified regardless: this review's HEAD suite run had zero errors.
- **N4 — step 0's method deviates from the plan's letter.** The plan names the three-dot
  `git diff int-p5b...saguaro/q1-<b>`; the coder used two-dot/unique-commit history because the merge
  bases predate int-p5b (REPORT:36-38, disclosed). This review spot-verified the conclusion independently:
  q1-p5-conv-identity and q1-p6-live-config-migrate have 0 commits touching serve/server.py; q1-p6-turbo's
  3 commits touch only turbo regions (49e2213b3e's make_handler hunk adds `"available"` to
  /api/turbo/options — confirmed at the hunk); the p3 commits 3740e7bba6/bb647e45e4 touch /health and the
  wait deadline, with `_note_priority_cap` appearing only as a context line. "Nothing stays put" stands.

### Observations (for the manager, not this branch)

- **O1 — `make_loading_handler`'s `_authorized`** (serve/server.py:11569) is the second inline copy of
  the key check, outside `make_handler` — the plan scopes auth.py to "the key checks inside make_handler",
  so keeping it is correct; REPORT's OQ1 offers `auth.check_key` as the follow-up. Left to whoever does
  the http.py split.
- **O2 — the plan's admin list is narrower than ARCH-16's admin row** (pulls, `set_turbo`/`turbo_info`,
  `set_think_budget`, `set_priority_idle`, `report`, telemetry stay — REPORT's OQ3). This branch moved
  exactly the plan's list; correct per the binding-conformance rule.
- **O3 — the report is tracked, the plan says "untracked".** The coder force-added REPORT-p11-server-split-b.md
  past the shared info/exclude, disclosing it as O1 (house precedent: REPORT-int-p5b.md and the branch
  reports before it; the run instruction said commit the report). The artefact exists and is accurate;
  noted, not a conformance failure.

## Plan conformance

| # | Plan item (PLAN-p11-server-split-b.md) | Status |
|---|------------------------------------------|--------|
| 1 | First, list which of the moved functions the active branches change (six named branches); anything an active branch edits stays put, said | done (REPORT:34-57 step-0 table; conclusion "nothing stays put"; spot-verified by this review — N4's method deviation disclosed) |
| 2 | serve/admin.py: `set_context`, `set_port`, `network_info`/`set_allow`, `models_info`, `model_settings`, `switch_model`, the model delete path | done (53d6b8545f — all seven present incl. the private helpers `_restart_with`/`_reload`/`_save_context`, `_restart_on_port`/`_save_port`, `_delete_running`/`finish_delete`, serve/admin.py:36-345) |
| 3 | serve/auth.py: the key checks inside `make_handler` as functions, `_note_priority_cap`; FairLock stays (P5 replaces it) | done (58f40cbe76 — `check_key`/`response_owner`/`manage_local_only`/`note_priority_cap`, serve/auth.py:27-69; FairLock stays serve/server.py:447; `make_loading_handler`'s own check correctly left, O1) |
| 4 | Security behaviour identical: every route keeps exactly today's key/admin checks; add a test that walks the route table and asserts each route's auth requirement before and after | done (375ef74063 — serve/test_route_auth.py, 8 tests; verified by this review before: 8 OK on the extracted pre-move tree, after: 8 OK on HEAD, file byte-identical across both moves) |
| 5 | Thin delegators on Service (part A's rule) | done (every moved Service method is a one-line `return admin.X(self, …)` / `auth.X(self, …)` — serve/server.py:4497,4932,4969,4981,4984,5050,5069,5105,5108,5111,9882,9890,9470) |
| 6 | One move-only commit per module | done (53d6b8545f touches serve/admin.py + serve/server.py only; 58f40cbe76 touches serve/auth.py + serve/server.py only; per-commit stats verified) |
| 7 | Cleanup separate | done (verified nothing owed: no dead import, no dead code — `config_names`/`hashlib`/`hmac`/`key_entries`/`parse_allow`/`priority_idle_seconds`/`PRIORITY_NAMES` all still live in server.py; N1's comments are the residue, disclosed in REPORT) |
| 8 | Serve suite green after each commit | done (scratch/serve-baseline.log 2286+2 documented flakes, serve-suite-admin.log 2294+2, serve-suite-auth.log 2294+2 — the two flakes are the ones REPORT-int-p5b.md:106 documents; this review's HEAD run: Ran 2294, OK, skipped=24, 0 errors; N3's rerun-log gap noted) |
| 9 | REPORT-p11-server-split-b.md | done (372c145790; the plan's word is "untracked" — the coder committed it per the run instruction and house precedent, disclosed as O1/O3 above; the report exists and matches the tree) |

No plan item is uncarried; nothing was left to a later step beyond what the plan itself scopes out (O2).

## Tests this review ran (CPU-only, one module at a time, `CUDA_VISIBLE_DEVICES=` empty, `TMPDIR=scratch`)

- serve.test_route_auth — 8 OK on HEAD; 8 OK on the extracted pre-move tree (scratch/pin-base, since removed)
- serve.test_dashboard — 102 OK; serve.test_models — 70 OK; serve.test_security — 6 OK
- serve.test_priority — 101 OK; serve.test_errors — 24 OK; serve.test_response_jobs — 21 OK (1 skip)
- Full serve suite on HEAD — Ran 2294, OK, skipped=24 (scratch/review-serve-suite.log); the coder's two
  documented flakes did not reproduce
- tools/lint/err_lint.py on the four touched Python files — clean; tools/lint/layering.py — warn-only,
  exit 0 (scratch/review-layering.log); each commit's server.py compiles (py_compile at 375ef74/53d6b85/58f40cb)
- No GPU, no engine, no `nvidia-smi`, no CUDA/HIP binary; nothing read, listed or written outside the worktree

## GPU tests owed to the manager

**None from this diff** — the split is CPU-only Python (no engine source, no C++, no generated file, no
card code); serve/qfn_engine.py has a 0-line diff and the extract rule was never engaged. The pre-existing
GPU debts int-p5b lists ride unchanged. (Agrees with REPORT's "GPU work owed to the manager: none".)

Rules checked: none touched — plans/arch-next/SPEC-saguaro.md is not in this worktree (no SPEC file is
tracked), and the diff changes no SPEC rule's subject: no engine, wire, schema, docs or tuning-table
input moved; the change is serve/-internal Python only.