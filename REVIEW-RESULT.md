# REVIEW-RESULT.md - p5-legacy-driver (P5 item 7: LegacyDriver)

MERGE-WITH-NITS

Read-only review of `git diff ad5fbaaaa55772cf9f0aacb836a268d70be7d6d6..HEAD` (4 commits: the driver
dafb140079, the fake legacy engine edea51ebe0, the tests + the fixes they turned up 419ca90a0e, the report
8c3a6e0f65; 4 files +1536/-0: serve/legacy_driver.py new 707, serve/fake_legacy_engine.py new 138,
serve/test_legacy_driver.py new 496, REPORT-p5-legacy-driver.md new 195) against PLAN-p5-legacy-driver.md
and REPORT-p5-legacy-driver.md. No blocking finding.

## Checks (each with file:line)

- **Feature-OFF byte-identical**: the diff adds files and modifies nothing; no module imports
  serve.legacy_driver outside its own test (grep over serve/ and tools/ finds none), so nothing on any
  running path changes. serve/server.py, serve/qfn_engine.py (0-line diff), engines/, wire/schema.toml
  all untouched - the diff stat is the proof.
- **The generated-file rule**: serve/qfn_engine.py carries a 0-line diff, so the source + generator route
  is not engaged; the report's note that the generator is inapplicable in this tree (extract_qfn_engine.py
  and engines/qfn/serve deleted at ancestor 3b064de7d9, the file declares itself the source at its head)
  matches the int-p5a review's verification.
- **Correctness - the mapping**: map_line (serve/legacy_driver.py:82-166) reads every line wire/schema.toml
  names; I re-verified each event name against serve/wire's BY_NAME (all of token / done / err / pp /
  resume / rhb / stat / info / bidle present; paused / resumed absent from the schema, as the test
  test_legacy_driver.py:138-143 pins). The DONE field order matches the schema's line note
  (wire/schema.toml:484: produced prompt prompt_ms decode_ms finish draft_acc draft_off resume hits
  lookups - legacy_driver.py:100-116). The rid strip in multi mode (legacy_driver.py:92-95) matches
  StrataEngine._route's tagged-line shape (serve/server.py:2125-2133), including the drop rule for a
  gone request (legacy_driver.py:353-361 vs server.py:2125-2133: T/LP/PP/DONE dropped, ERR falls through
  to the control queue - the same outcome here).
- **Correctness - the request spelling**: gen_line's GENI/GEN form (legacy_driver.py:427-435) matches
  StrataEngine's (server.py:2620, server.py:2879); the greedy `temperature=0`-and-drop-the-sampled-keys
  rule (legacy_driver.py:444-463) matches StrataEngine.sampling_keys' greedy path (server.py:2490-2496;
  penalties and the rest of the table are the caller's until the seam - disclosed, N3).
- **Correctness - the one error envelope**: EngineErr.kind = errors.ENGINE_FAULT, LegacyDied.kind =
  ENGINE_FAULT after output / MODEL_LOADING before (legacy_driver.py:63-79); errors.py:63,66 give
  MODEL_LOADING = ERR-7 / 503 retryable and ENGINE_FAULT = ERR-9 / 500, matching the SPEC's closed table
  (ref/SPEC-saguaro.md:178,180); errors.from_exception is the one conversion and the tests pin both codes
  and both statuses (test_legacy_driver.py:300-304, :339-340, :356). No error body is built outside
  serve/errors.py.
- **Correctness - the handler's path**: generate() (legacy_driver.py:516-593) is the Engine protocol
  server.py:348-351's Service.run consumes (ids, max_new, sampling, cancel, embeddings; token ids out,
  None heartbeats, the end as an error), a superset signature; the early-stop drain (legacy_driver.py:
  621-650) mirrors StrataEngine.generate's finally (server.py:2740-2793) minus the PAUSE-keep branch -
  which the plan's "paused/resumed absent" requires; the ERR tail (_done_after_err,
  legacy_driver.py:595-619, ERR_DONE_S at :195) mirrors server.py:2807-2830 including the put-back of the
  None end.
- **Locks**: four leaf locks - wlock (send only, legacy_driver.py:421), _arrived_lock (:479-481),
  _routes_lock (:355-356, :369-370, :483-484, :489-491, :531-532, :590-591), _rank_lock (:498-502). No
  nesting anywhere: request() takes _arrived_lock, releases, then _routes_lock, then send's wlock in
  sequence; the EOF publication snapshots the routes under one acquisition (legacy_driver.py:369-372). No
  lock-order cycle exists (one lock held at a time on every path).
- **Threads / stdout interleaving**: one steady reader (open/read_lines, daemon) plus the handshake reader
  (wait_ready, daemon, ended by the caller's failure path - documented at :207, :236-237); EOF goes to the
  control queue and every route (:363-374). Every print carries flush=True (legacy_driver.py:256, :343,
  :347, :501), and the no-rank-support line is said under _rank_lock once per connection (:495-502) - the
  test test_legacy_driver.py:386-396 pins both the once and the arrival-order wording.
- **Tests that really exercise the change**: the plan's four scenarios run against a real fake engine
  subprocess over real pipe pairs (spawn, test_legacy_driver.py:37-42): Request (:181-229), Cancel
  (:261-286, a real-time drain with the scripted 0.05 s token delay), EngineError (:291-312) and
  EngineErrorMidAnswer (:315-325), EngineCrashEarly (:330-341) and EngineCrashMidAnswer (:344-363) - plus
  the handshake, the multi rid routing over two threads, ranks, keep-alive, the backoff ladder and the
  handler's side. The scripted ids (fake_legacy_engine.py:104) are deterministic, so the tests tell the
  requests' answers apart. I re-ran the module: **34 tests, OK** (20 s, CPU only), matching the report.
- **No test weakened**: the diff adds one new test file and touches no existing test; no assertion was
  changed from answering to refusing anywhere in the range.
- **No paths outside the repo, no secrets**: the tests derive ROOT from __file__ (test_legacy_driver.py:
  26-34); the fake engine lives in serve/; the driver imports only serve.errors and serve.gpu_map. No
  credentials or out-of-repo paths in any of the four files. The coder's scratch artefacts sit untracked
  under scratch/ (disclosed, REPORT:185-187).

## Findings by severity

**Blocking**: none.

**Nits (non-blocking)**:

- N1 (disclosed, REPORT:181-184): the report is committed (8c3a6e0f65) against the plan's "untracked"
  note - the tracking status only; the house precedent is uniform (REPORT-int-p5a.md,
  REPORT-p5-rank-counters.md, REPORT-p5-engine-client.md are tracked, pasted the shared exclude the same
  way). The plan's required artefact is present.
- N2 (disclosed, REPORT:162-165, 155-161): the driver is not wired into serve/server.py - the engines keep
  running on StrataEngine until the driver seam after EngineClient's merge, which the plan's own framing
  ("keep running", "EngineClient in review") anticipates. Consequence: the "identical request path" test
  (handler_run, test_legacy_driver.py:458-468) is a local re-implementation of Service.run's shape, not
  the real Service.run, and the identity against EngineClient is pinned only at the shared surface + the
  shared wire-3 event names until both drivers land. The manager should hold the seam step to reconciling
  EngineGone (defined in both drivers, legacy_driver.py:57-60) and the two generate() presentations.
- N3 (disclosed, REPORT:166-170): sampling_keys is the core subset (legacy_driver.py:437-469); the full
  table - penalties, think, strata_tune, Turbo, logit_bias, restore, gt, cvec (server.py:2448-2513) -
  stays the caller's until the seam. A production wiring today would drop those keys; disclosed.
- N4 (wording, not behaviour): the docstring at legacy_driver.py:440-442 says `temperature=0` "is not
  forwarded as a sampler key", but the code does forward `temperature=0` (legacy_driver.py:447-448) - as
  StrataEngine's greedy path does (server.py:2490-2496); what the greedy path drops is the other
  sampled-path keys. The behaviour matches StrataEngine; the sentence reads backwards.

**Observations**:

- O1: read_lines' stdout loop (legacy_driver.py:330) does not catch OSError/ValueError from a pipe closed
  under it (a restart's close taking the process): the reader thread would die without publishing EOF,
  and a waiting generate() would keep yielding heartbeats until an external watchdog ends it. This is a
  faithful mirror of EngineClient.read_lines' shape (scratch/engine_client_ref.py:201-227, the in-review
  branch), so it is inherited, not introduced here - but the seam should give both readers the guard the
  handshake reader already has (legacy_driver.py:283-284).
- O2: the per-connection request state (self.last / self.progress / self.stat, legacy_driver.py:217-220)
  is last-writer-wins under concurrent multi requests (two generate() calls share the driver); it mirrors
  StrataEngine's engine.last semantics and the MultiRequest test pins only the tokens, so this is the
  existing semantics carried over, not a regression - worth a look when the seam lands.
- O3: rid= is appended to the request line whenever the caller passes a rid, even on a solo engine
  (legacy_driver.py:467-468, gated on self.multi only for the route at :482-484); a solo engine would
  read an unknown key. Caller-error territory; noted.

## Plan conformance

The plan (PLAN-p5-legacy-driver.md) names no PLAN-UPDATE or RCA as binding; its references are
ref/PLAN-migration.md P5 items 3 and 7 (item 7 "LegacyDriver for unported engines (M)" is this branch's;
item 3 EngineClient is the in-review branch, read for the interface only) and ref/ARCH-saguaro.md.

| # | PLAN item | Status |
|---|---|---|
| 1 | Base: int-p5a (ad5fbaaaa5 - wire 3 schema, handshake, errors envelope, rank counters) | done (the branch's parent is ad5fbaaaa5; dafb140079's parent) |
| 2 | Read ref/PLAN-migration.md P5 items 3 and 7, ref/ARCH-saguaro.md (LegacyDriver / EngineClient / driver) | done (the report maps item 7's words to the code; the commits cite ARCH 0 / 1.1; both refs present in the tree) |
| 3 | CPU only | done (the tests spawn a pure-Python fake engine; I re-ran them CPU-only) |
| 4 | Read the in-review branch saguaro/q1-p5-engine-client for the interface, do not depend on unmerged details | done (the branch exists; the surface is mirrored name-for-name; nothing is imported - this tree has no serve/engine_client.py and nothing imports it) |
| 5 | LegacyDriver: the same server-side interface over today's maya-style engines, their stdin/stdout protocol unchanged | done (dafb140079; the driver owns the pipes' traffic, the protocol untouched) |
| 6 | Requests in, tokens/usage/errors out mapped onto wire-3 frames | done (map_line, legacy_driver.py:82-166; every event a wire.BY_NAME message, the token/done/err fields the schema names - pinned by the MapLine and frame tests) |
| 7 | And the one error envelope | done (EngineErr ERR-9; LegacyDied ERR-9 after output / ERR-7 before; through errors.from_exception - the tests pin codes and statuses) |
| 8 | Ranks degrade to arrival order (log once that the engine has no rank support) | done (serves_ranks = False, legacy_driver.py:196; the arrival counter :478-481; the once-per-connection line :495-502 - both tested, test_legacy_driver.py:368-396) |
| 9 | paused / resumed absent | done (no legacy line maps to them; the schema names none; the BPAUSE/BRESUME and no-event-rides-a-request tests pin it, test_legacy_driver.py:138-143, :213-221) |
| 10 | Tests: a fake legacy engine process (scripted lines) driving the driver through a request, a cancel, an engine error, an engine crash | done (419ca90a0e; serve/fake_legacy_engine.py + the four scenario classes over real pipes; 34 tests OK, re-run here) |
| 11 | The server's request path is identical for both drivers from the handler's side | done at the surface the plan conditions on (generate() is the Engine protocol server.py:348-351's shape; the HandlerPath tests pin the consumption and the envelope; the identity against EngineClient rides the shared surface + event names until its merge - the plan's own "in review, do not depend" condition, disclosed as the report's open question 1; see N2) |
| 12 | No engine source changes | done (the diff touches no engine file, no schema, no server - three new serve/ files + the report) |
| 13 | REPORT-p5-legacy-driver.md | done (present, 8c3a6e0f65; committed rather than left untracked per the plan's note - disclosed, the tracking status only, the house precedent; see N1) |

Every plan item has its commit; the two disclosed deviations (the report's tracking status, N1; the wiring
left to the seam, N2) are interpretations of the plan's own framing, not plan items left undone, and both
are carried as nits above. No test changed from answering to refusing; no assertion weakened.

## Tests run (CPU only, one module at a time)

- `serve.test_legacy_driver` - 34 tests, OK (re-run here, 20 s; matches the report's twice-OK claim).
- No GPU code built or run, no engine, no nvidia-smi. **GPU tests owed to the manager: none** - the plan
  is CPU-only and nothing in the diff is card-dependent. The report's optional card-side check (LegacyDriver
  over a real saguaro-glm --serve beside StrataEngine, REPORT:130-133) is listed for the manager's
  convenience, not required by the plan.

Rules checked: VER-6, R24 (the review_lint contract, ref/SPEC-saguaro.md:293 and ref/PLAN-migration.md:378);
ERR-7, ERR-9 (ref/SPEC-saguaro.md:178,180 - the driver's kinds and statuses against the closed table);
SCHED-4 (ref/SPEC-saguaro.md:125 - ranks degrade to arrival order; item 4's rank machinery is not in this
tree). The brief's plans/arch-next/SPEC-saguaro.md path is absent from this worktree; ref/SPEC-saguaro.md
is the spec here (the prior reviews' note). tools/review_lint.py run on this file: OK.

REVIEW-RESULT.md the only file written and committed (tracked, named-path add); no code edited; no GPU, no
engine, no nvidia-smi; no path outside the worktree; no sub-agents; no questions asked; relative paths
only; no cd .., no git stash, no git add -A; no attribution lines.