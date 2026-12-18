# REPORT-p11-server-split-b — 1.4 P11 item 1, part B: serve/admin.py + serve/auth.py out of serve/server.py

Branch `saguaro/q1-p11-server-split-b`, base `saguaro/q1-int-p5b` = `0befbe9e0d`. Every step of
`PLAN-p11-server-split-b.md` is carried out; the working tree is clean. CPU-only throughout — no
GPU, no engine, no `nvidia-smi`, no CUDA/HIP test binary. This file is force-added past the shared
`info/exclude` that names `REPORT-p11-server-split-b.md` (line 1759), the house way (precedent:
REPORT-int-p5b.md and the branch reports before it; the plan's "untracked" note is the exclude's
default, the run instruction's "commit it" and the house precedent win — disclosed as O1 below).

## Summary

- **Three commits**, the plan's rules as part A (thin delegators, one move-only commit per module,
  cleanup separate, serve suite green after each commit):
  | # | commit | what |
  |---|--------|------|
  | A | `375ef74063` | `serve/test_route_auth.py` — the route table's auth requirements pinned (the plan's "add a test that walks the route table and asserts each route's auth requirement before and after"): 8 tests, green at the base, untouched by both moves |
  | B | `53d6b8545f` | `serve/admin.py` out of `serve/server.py` — move-only: the Settings/Models/Network admin (15 functions, 347 lines), the Service methods thin delegators |
  | C | `58f40cbe76` | `serve/auth.py` out of `serve/server.py` — move-only: the key checks inside `make_handler` as functions + `_note_priority_cap` (4 functions, 69 lines), thin delegators |
- **Nothing stays put.** The plan's first step — list which of the moved functions the active
  branches change — came up empty for every target (below). The p3-lineage and p6-turbo branches do
  edit `make_handler`, but at route level only: none of their hunks touch a key check,
  `_note_priority_cap` or any admin method.
- **Security behaviour identical.** Every route keeps exactly today's key/admin checks: the route
  table's auth pin (commit A) passes unchanged on the final tree, and the serve suite is green
  after each commit (2294 tests; the only two errors are the plan's documented subprocess-timeout
  flakes, both OK on the once-rerun, as at the base).
- **No cleanup commit was owed.** After the two moves `serve/server.py` has no dead import and no
  dead code (checked by an AST/word-count pass over the three files: the only flagged name is the
  `from __future__ import annotations` future import; the private helpers that moved with their
  callers were removed in the move commits themselves — their code exists once, in the new module).
- Net: `serve/server.py` 13301 → 13020 lines; `serve/admin.py` +347, `serve/auth.py` +69,
  `serve/test_route_auth.py` +262. 4 files changed, 698 insertions(+), 300 deletions(-) vs base.

## Step 0 — which of these the active branches change (the plan's first step)

Method: for each active branch, its unique commits (`git log saguaro/q1-int-p5b..saguaro/q1-<b> --
serve/server.py`; the three-dot diffs were not usable — the merge-bases predate int-p5b, so they
carry inherited history), and for each commit its old-side hunk ranges checked against every target
function's range in that commit's parent file (`scratch/branch_conflicts.py`; the write-up in
`scratch/branch-analysis.md`, untracked). Targets: the admin set (`Service.set_context` +
`_restart_with`/`_reload`/`_save_context`, `set_port` + `_restart_on_port`/`_save_port`,
`network_info`, `set_allow`, `models_info`, `model_settings`, `switch_model`, the delete path
`delete_model`/`_delete_running`/`finish_delete`) and the auth set (`Handler._authorized`,
`Handler._response_owner`, `Handler._mapi_gate`'s key part, `Service._note_priority_cap`).

| branch | unique commits touching serve/server.py | target functions touched |
|---|---|---|
| `q1-p5-conv-identity` | 0 | none |
| `q1-p6-live-config-migrate` | 0 | none |
| `q1-p3-pause-engine` | 22 | none — `make_handler` hunks are /health's `over_allocated` (3740e7bba6) and the wait_expired deadline on routes (bb647e45e4), all verified outside the key checks' ranges (the targets exist under the same names in those commits' parents) |
| `q1-p3-mem-thread-pregrow` | 22 (the same set) | none, as above |
| `q1-int-p3c` | 24 | none — adds the p3-force /health flags (89b80198fa, 1bbced4f98), same verdict |
| `q1-p6-turbo` | 3 | none — its one `make_handler` hunk (49e2213b3e) adds `"available"` to the /api/turbo/options response, not a check |

**Conclusion: no active branch edits any moved function — every named function moves.** (The
delegator edits at `_authorized`/`_response_owner`/`_mapi_gate`/`_note_priority_cap` sit in regions
no branch touches, so the merges stay clean either way.)

## What changed

### Commit A — `serve/test_route_auth.py` (the before/after pin)

The plan: "add a test that walks the route table and asserts each route's auth requirement before
and after." The module carries the server's whole route table — every path `do_GET` / `do_POST` /
`do_DELETE` / `do_OPTIONS` answer (mirroring `docs/USING.md`'s API rows, which
`tools/test_api_doc.py` matches against the code) — as `(method, path, requirement, body,
status_with_key, run_without_key)` rows, and walks it three ways against a real served `Service`
(MockEngine, 127.0.0.1, port 0):

1. **with a key set** — every keyed route answers the keyless request with 401 and the ERR-3
   envelope (`authentication_error`); every open route answers without it (the exact status where
   traced: `/`, `/health`, `/fonts/…`, `/web/app.css` 200, the OPTIONS preflight 403 with no
   `cors_origins`);
2. **with the right key** (Bearer and x-api-key) — the safe routes pass the door at their traced
   statuses (the traced set includes the moved admin routes' GETs: `/api/context`, `/api/port`,
   `/api/network`, `/api/turbo`, `/api/turbo/options`, `/api/savings`, `/api/report`, and the
   delete path's 404s); a wrong key and no key both 401;
3. **with no key set** — no route answers 401 (the key check says nothing when no key is
   configured), and the manage rule's this-PC half is pinned: loopback reaches `/api/delete`'s gate
   with no key set (404 for a name nothing matches, not a refusal).

The CSRF door is pinned in its order (do_POST's foreign-Origin refusal after the key, do_DELETE's
before it, GETs have none), and the own-page checks (application/json only — the 415). Rows whose
keyed or keyless request would reach the network (`/api/update`, `/api/catalog` — the latter reads
the PC's cards through `setup.gpus()`, which runs `nvidia-smi`), start a pull, or move the engine
run keyless-401 only or are excluded from the walks — the test adds no `nvidia-smi` path and no
side effect. 8 tests; green at the base (before either move) and green untouched on the final tree.

### Commit B — `serve/admin.py` (move-only)

The Service's admin as functions of the Service, each taking `svc` and doing what the method did —
every body is the method's, `self.` → `svc.`, the two thread spawns (`_reload`, `_restart_on_port`)
carrying `svc` as their first argument:

- `set_context` (+ `_restart_with`, `_reload`, `_save_context`) — the Settings' context reload;
- `set_port` (+ `_restart_on_port`, `_save_port`) — the dashboard's Port;
- `network_info`, `set_allow` — the Network allow list;
- `models_info` — the Models page's listing;
- `model_settings`, `switch_model` — the Models page's settings and Switch;
- `delete_model`, `_delete_running`, `finish_delete` — the delete path.

The Service methods are thin delegators (`return admin.X(self, …)`); the six private helpers moved
with their callers and are gone from server.py (verified: no test, no tool, no other server.py site
called them — only a comment in `test_dashboard.py` names `_restart_with`, still accurate). What
the admin shares with the rest of the server stays and is reached through `svc`:
`_save_run_config`, `_model_path`, `_is_running`, `_restart_busy`, `_restart_into`, `models_root`,
`pull_slot`. `parse_allow` and `priority_idle_seconds` stay serve/server.py's (they serve the queue
and `main()` too); `network_info` and `set_allow` read them lazily — server.py imports admin at its
top, so a module-level import back would cycle; the lazy read is the file's own way of reaching
across. The plan's admin list stops at the delete path: `set_priority_idle`, `set_think_budget`,
`set_turbo`/`turbo_info`, `report`, the pulls and the telemetry rows of ARCH-16's admin line stay
in server.py for a later part (the plan names them; this branch does not move them).

### Commit C — `serve/auth.py` (move-only)

The key checks inside `make_handler` as functions, plus `_note_priority_cap`:

- `check_key(headers, entries)` — the door: the `Authorization: Bearer` / `x-api-key` key against
  the config's key entries, constant-time compare, as ever; the entry that let the request in comes
  back for `_auth_key`;
- `response_owner(headers, has_key)` — the /v1/responses owner: `"public"` with no key set, else
  the key's sha256;
- `manage_local_only(ip)` — the manage rule's this-PC half (the tuple `_mapi_gate` held);
- `note_priority_cap(svc, label, asked, cap, what)` — `Service._note_priority_cap`'s body (the one
  line per key for the whole run); it reads `PRIORITY_NAMES` lazily from serve/server.py.

The thin delegators: `Handler._authorized` keeps its shape (the `_auth_key` reset, the no-key-set
pass, the ERR-3 refusal) and calls `check_key(self.headers, key_entries(svc.api_key))`;
`Handler._response_owner` is the one-line call; `Handler._mapi_gate` keeps its structure and its
membership test becomes `manage_local_only(ip)`; `Service._note_priority_cap` is the one-line
delegation. The key's parsers stay serve/server.py's (`key_entries` / `key_list` — the checks take
the parsed entries, so no cycle and no parser moves).

**Stays put, per the plan and the analysis:** `FairLock` (the plan's note: P5 replaces it), the key
parsers, and `make_loading_handler`'s own `_authorized` (serve/server.py:11569 — "the real
handler's check, against the config's key": outside `make_handler`, so outside the plan's scope; a
follow-up `serve/auth.py` can serve — see Open questions). The active branches' `make_handler`
edits are elsewhere in the function (step 0), so the moves' delegator edits do not overlap them.

## Tests run and their results (CPU-only, one module at a time, `TMPDIR=scratch`,
`CUDA_VISIBLE_DEVICES=` empty; logs under `scratch/`)

- **Baseline (base tree, before any change):** serve suite
  (`unittest discover -s serve -p "test_*.py" -t .`) — **Ran 2286, errors=2, skipped=24**
  (`scratch/serve-baseline.log`): the two errors are exactly the plan's documented subprocess-timeout
  flakes — `test_load_crash.RealCrash.test_a_direct_start_stands_with_the_crash_page` and
  `test_starting.RealStart.test_a_failed_load_stands_with_the_error_and_offers_the_last_config`
  (both `p.wait(15)` TimeoutExpired on a load wrapper). Once-rerun, one at a time: **18 OK**,
  **24 OK** — the baseline is green as int-p5b recorded it.
- **Commit A:** `serve.test_route_auth` — **8 OK** at the base (twice: once fixing the /api/tokens
  body shape — the context meter takes a chat request's `messages`, not `content` — the first run's
  two RemoteDisconnected errors were that one row).
- **Commit B:** `serve.test_route_auth` **8 OK** (the pin, untouched by the move), `serve.test_dashboard`
  **102 OK** (the context-reload and dashboard routes), `serve.test_models` **70 OK** (the delete
  path, `model_settings`, `finish_delete`); `err_lint` clean; layering warn-only, exit 0 — the
  `serve/admin.py:33` config_names import (the `serve/model_api.py:13` pattern) lands in the
  pre-existing `server -> tools` edge class; the lint counts edge classes, not per-file edges
  (int-p11a fold, review nit N2);
  full serve suite — **Ran 2294, errors=2, skipped=24** (`scratch/serve-suite-admin.log`), the same
  two flakes, once-rerun **18 OK** + **24 OK**. Green.
- **Commit C:** `serve.test_route_auth` **8 OK** (untouched), `serve.test_security` **6 OK** (the
  R7 key-ceiling review), `serve.test_priority` **101 OK** (the key priorities, the rank ceilings,
  `_note_priority_cap`/`_note_rank_cap`), `serve.test_errors` **24 OK** (the envelope),
  `serve.test_response_jobs` **21 OK, 1 skip** (`response_owner`); `err_lint` clean; layering no new
  edge (`serve/auth.py` imports stdlib only); full serve suite — **Ran 2294, errors=2, skipped=24**
  (`scratch/serve-suite-auth.log`), the same two flakes, once-rerun **18 OK** + **24 OK**. Green.
- **No test was weakened:** one new test file (commit A); no existing test's assertions touched by
  either move (the moves change no test's imports or expectations — every test reaches the moved
  code through the Service methods / the routes, which keep their signatures and behaviour).
- The lints the house runs on serve/ changes: `err_lint` clean on all three files after each commit;
  `layering` warn-only, exit 0, no new edge class (`serve/admin.py`'s config_names import lands in the
  pre-existing `server -> tools` class — the lint counts classes, not per-file edges; int-p11a fold,
  review nit N2); `stdout_lint` scans C/C++ only (the moved
  Python `print(..., flush=True)` calls are untouched and stay flushed).

## GPU work owed to the manager

**None from this diff.** The split is CPU-only Python (no engine source, no C++, no card code, no
generated file): `serve/admin.py`, `serve/auth.py`, `serve/test_route_auth.py` and the delegators
touch no GPU path, and `serve/qfn_engine.py` is untouched (0-line diff — verified: it is not in the
three commits' file lists, and the rule "never edit it by hand / run
`tools/saguaro/extract_qfn_engine.py`" was never engaged). The pre-existing GPU debts int-p5b
lists for the manager (the merged tree's CUDA + HIP gfx906 builds, the wire-3 emission with its
builds, the rank key's landing on card, the migration's P5 exit items) ride unchanged — this
branch adds nothing to them and runs nothing card-side.

## Open questions / follow-ups

1. **`make_loading_handler`'s `_authorized`** (serve/server.py:11582) is the second copy of the key
   check, outside `make_handler` — the plan scopes auth.py to "the key checks inside make_handler",
   so it stayed. `auth.check_key(self.headers, key_entries(state.api_key))` would serve it
   identically; left to whoever does the http.py split (or a small follow-up), not done here to
   keep the move-only commits in scope.
2. **The lazy reads** (`admin.network_info`/`set_allow` → `serve.server.parse_allow`/
   `priority_idle_seconds`; `auth.note_priority_cap` → `serve.server.PRIORITY_NAMES`) exist because
   server.py imports the new modules at its top. If a later part moves `parse_allow`/
   `priority_idle_seconds`/`PRIORITY_NAMES` to a leaf module (queue.py per ARCH-16, say), the lazy
   reads become plain imports. Noted, not done — the plan's list does not name them.
3. **The plan's admin list is narrower than ARCH-16's admin row** (which also names the pulls,
   `set_turbo`/`turbo_info`, `set_think_budget`, `set_priority_idle`, `report`, the telemetry rows).
   This branch moved exactly the plan's list; the rest stays for the part that owns them.
4. **Report tracking** (O1 above): the plan says "REPORT-p11-server-split-b.md untracked"; the run
   instruction says commit it, and the house precedent (every branch report force-added past the
   shared exclude) commits it. Committed, disclosed.

## Rules checked

- No GPU, no engine, no `nvidia-smi`, no CUDA/HIP test binary — every run CPU-only
  (`CUDA_VISIBLE_DEVICES=` empty, `TMPDIR=scratch`); the one route that would reach `nvidia-smi`
  (`/api/catalog`, through `setup.gpus()`) is pinned keyless-401 only, never run against a live
  server in the new test.
- Stayed inside the worktree: every path relative; no read, list or write outside it (the shared
  `info/exclude` path appears only in `git check-ignore`'s own output); temp files and logs under
  `scratch/` (gitignored).
- No sub-agents; no questions asked; every step carried through to the committed report.
- Only the plan's named tests run (the serve suite, one module at a time for the focused checks).
- `serve/qfn_engine.py` never edited (not in any commit's file list).
- Committed after each step with named paths (`git add serve/…`, never `git add -A`); no
  Co-Authored-By / Claude-Session / Assisted-by lines; no `git stash`, no `cd ..`, no `pkill -f` /
  `pgrep -f`.
- No SPEC/plan file touched; the diff changes no generated file (wire/schema, env_reads_allow,
  docs/SETTINGS.md, tuning tables — none of the generators' inputs moved).