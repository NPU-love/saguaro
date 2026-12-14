# REVIEW-RESULT.md - port-cache-clear-api

**Verdict: MERGE-WITH-NITS**

Reviewed `git diff bb4060d8ad9b2a6fd36d512b2cfeb6c4be53054b..HEAD` (2 commits: 6b701805b0 the port - NOTICE.md,
docs/SETTINGS.md, docs/USING.md, serve/server.py, serve/test_cache_clear.py, +280/-1; ea8a1d4d81 the report)
read-only against PLAN-port-cache-clear-api.md and REPORT-port-cache-clear-api.md. The port is correct and
faithful to the plan: the endpoint empties what this server owns (the Monitor's Conversations rows and the
sessions' registry), keeps a row with a turn running, answers the engine's figures rather than claiming them,
ships behind SAGUARO_CACHE_CLEAR_API (default off, 501 naming the switch), credits Basalt #2576 in NOTICE.md,
and carries 5 CPU-only tests that really exercise the change. No correctness bug found. Three NITs and four
INFOs below; none blocks the merge.

## Verification performed (all CPU-only, worktree-only, tests one at a time)

- **The trace holds.** No clear endpoint existed at the base (the `/slots` and strata routes are the only
  POST families); the server's conversation cache is `Service.convs` (serve/server.py:4175) and
  `Service.conv_sessions` (:4183); the engine's holds have no server wire to release - `holds_conversation`
  (serve/qfn_engine.py:3044-3057) only reads the driver's slot tables, and the driver's `_send` vocabulary is
  BGEN/BSTOP/BYIELD/SAVE/RESTORE. The plan's cited item was recovered from this repo's history
  (`git show 71f05ad696:REPORT-up-sweep-1213b.md`, lines 412-414 match the plan's excerpt) - the deviation
  (the plan's source path is outside the worktree) is disclosed in REPORT §0 and is the right call.
- **Feature OFF is unchanged.** The do_POST change adds one branch matching only the new path
  (serve/server.py:10404-10406); every existing route is untouched. The switch is read per request
  (:10689); unset or `=0` gives the 501 (tested, test_cache_clear.py:85-92). The 501-without-the-switch is
  new-route behaviour only - the route did not exist at the base.
- **Locks.** `status_lock` is a plain non-reentrant `threading.Lock()` (serve/server.py:4220);
  `clear_conversation_cache` acquires it exactly once (:6413) and the only call inside the lock that leaves
  Service is `_conv_held` -> the engine's `holds_conversation`, which takes no lock (qfn_engine.py:3044-3057 -
  a list scan). The same under-lock call pattern already exists in `_convs_list` (:6311), so no new nesting.
  `del self.convs[k]` iterates a snapshot list (:6414) - safe; the eviction shape matches `_conv_prune`
  (:5980-5989, plain `del`, no side effects owed). No nested acquire, no deadlock surface.
- **Threads / stdout.** No new print anywhere in the change; the handler runs on ThreadingHTTPServer threads
  (server.py:11319) and the clear is atomic under the lock. The in-flight test drives a real second thread
  against the mock and pins both halves (row kept mid-turn, taken by the next clear) - test_cache_clear.py:175-214.
- **Generated file.** serve/qfn_engine.py is NOT in the diff (name-status verified). Regeneration is genuinely
  not owed: tools/gen_env_switch_table.py scans only TREES = ("src", "engines") with C/C++/CUDA extensions
  (:21-24) - the new `os.environ.get("SAGUARO_CACHE_CLEAR_API")` read in server.py is Python in serve/, outside
  the scan, like the other server-side switches. Verified by reading the generator.
- **Tests re-run here (the report's three modules, one at a time, TMPDIR under scratch/):**
  - `serve.test_cache_clear` - **5 OK** (7.6 s), reproducing the report's count.
  - `tools.test_settings_doc` - **5 OK**: the new SETTINGS.md row matches the scan of serve/'s reads.
  - `tools.test_api_doc` - **3 OK + 1 failure**, and the failure is proven pre-existing, not from this change:
    it is the `POST /slots/` family (serve/server.py:10407), and at the base bb4060d8ad the same branch exists
    (base server.py:10376) while the base tools/test_api_doc.py and base docs/USING.md carry no /slots entry
    (both `git show` greps empty). The new route passes both doc directions (the row exists in USING.md; no
    orphan). The report's disclosure (§3.3) is accurate.
- **Auth.** The new route sits behind the do_POST door check `_authorized` (server.py:10384-10386) like every
  POST - the destructive endpoint needs the API key.
- **House rules.** Commit 6b701805b0 touches exactly the 5 files the report names; ea8a1d4d81 the report only;
  no attribution trailers (grep over both commit bodies clean); no secrets; no paths outside the repo in any
  committed content; scratch/ is gitignored and uncommitted (check-ignore verified); the module docstring's
  endpoint list names the route (server.py:9-10); NOTICE.md's credit carries the repo, MIT License and the
  copyright holder (NOTICE.md:426-435).
- **GPU:** none touched, none owed for the change itself. The report's §5 card-test shape (the real-engine
  witness: off -> 501; on -> 200 with counts matching the Monitor and engine_held matching the panel; the third
  turn continuing exactly; the mid-answer clear keeping the row) is the manager's list as written; §6.1's
  engine-wire BCLEAR follow-up stays card-gated if taken.

## Findings

### NIT-1 - the sidecar's "stays" is true only until the next save rewrites it

`clear_conversation_cache` empties the in-memory registry (:6424) while its docstring says the labels'
sidecar "is not this cache and stays" (:6404-6407), and REPORT §1 repeats it. But `_conv_sessions_save`
rebuilds the sidecar FILE solely from the current registry (server.py:6146-6147: `data = {"sessions": {...
for sid, r in self.conv_sessions.items()}}` then `os.replace`), so the first labeled turn after a clear
overwrites the file with only the post-clear sessions - the previously kept labels are gone from disk too.
That is within design (the sidecar is "a convenience for the next start, never a state a request depends
on", :6138-6140, and the plan's scope is the cache), but the docstring/REPORT wording over-promises. One
sentence in the docstring ("the file's old entries go with the next save") would make it exact.

### NIT-2 - the off-switch 501 answers without reading a sent body

`_cache_clear` sends the 501 before `self._body()` (:10689-10693; the body read is on the ON path, :10694).
The sibling refusals read the body first - the supervisor refusal calls `self._body()` before its 409
(:10417) and `_slot_file` parses it before its 501s (:10617). On HTTP/1.0 with an unread request body the
close can RST and a client that sent one may see a connection reset instead of the 501 (small bodies pass -
the test's POST carries a JSON body and gets the 501 - but the edge is real for larger ones). Moving
`self._body()` above the switch check (it takes no fields either way) removes it.

### NIT-3 - `engine_held` also counts the in-flight rows; the docs do not say so

The held count (:6416-6417) runs before the in-flight skip (:6418-6420), so a row with a turn running counts
toward BOTH `in_flight` and `engine_held` - defensible ("what the engine still held at the clear" includes
the running turn's K/V) but the SETTINGS.md row, the USING.md row and the handler docstring describe the two
figures as disjoint without noting the overlap. One clause each would settle a reader's arithmetic.

### INFO-1 - an in-flight row's session record is cleared with the rest

`conv_sessions.clear()` (:6424) is unconditional, so a kept in-flight row loses its session record; the
Monitor's session grouping skips sessions absent from the registry (server.py:6555-6557), so that
conversation drops out of its session's grouping until its next turn re-touches the record
(`_conv_session_touch` re-creates a missing one, :6124-6131 - the report's claim, verified). Cosmetic and
self-healing; the test pins the row's retention by id, not the grouping.

### INFO-2 - the endpoint is not in the supervisor refusal list

The new branch precedes the supervisor refusal block (:10404 vs :10414-10425), so a supervised deployment
serves it. Disclosed as REPORT §6.4's open question (the endpoint restarts nothing and owns no config); a
manager decision, one tuple if refused.

### INFO-3 - the API test class is order-fragile (passes as written)

`CacheClearApi` shares one class-level Service/httpd and `test_with_the_switch...` expects exactly one row
and one session (test_cache_clear.py:110-111); it passes because unittest runs methods alphabetically and
`test_an_empty_cache...` pre-clears whatever ran before (:119), while `test_the_service_call_itself` uses its
own Service. A future test alphabetically before it that leaves rows would fail confusingly. Not a defect
today.

### INFO-4 - the report's process claims all check out

Named-path commits, the base-range diff matching the report's file list exactly (+280/-1 over 5 files), the
recovered-cited-report story (71f05ad696 verified to carry the item at :412-414), and the three test results
reproducing here (5 OK / 5 OK / 3 OK + the proven pre-existing failure).

## Summary

MERGE-WITH-NITS: the change is correct, the off path is byte-identical for every existing route, the locking
is a single non-reentrant acquire with no nested surface, the generated file is untouched and owes no
regeneration, the tests exercise the change over real HTTP against the mock, and the report is accurate in
every claim I could re-verify. The three NITs are wording/edge polish (sidecar-save semantics, body-read
order on the 501, the held/in_flight overlap note); the four INFOs are disclosed decisions and a cosmetic
grouping gap. GPU left entirely to the manager: nothing owed for the change itself; REPORT §5's real-engine
witness stands as the card list.