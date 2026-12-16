# REPORT-p2-metrics-owner - PLAN-p2-metrics-owner.md (1.4 P2 item 5: /metrics per owner + the load table)

ref/PLAN-migration.md P2 item 5, ref/ARCH-saguaro.md 13 (Metrics) and 5.1 (the Ledger), ref/SPEC-saguaro.md OBS-1/OBS-3/OBS-4,
ref/DECISIONS.md D-039. Branch `saguaro/q1-p2-metrics-owner`, three commits (one per step below) on top of the p2-ledger-lib
work. No GPU was used: no CUDA/HIP test binaries, no engine, no nvidia-smi. serve/qfn_engine.py was NOT touched - the brief
forbids hand-editing it, and on this branch its source (engines/qfn/serve/server.py) and the generator
(tools/saguaro/extract_qfn_engine.py) do not exist any more (3b064de7d9 made the generated file the source, then this branch's
family deleted both); the design needs no driver change anyway - see below.

## 1. What changed

**Step 1 (370e9b3f9c) - serve/mem_ledger.py, the report's other side.**

- The wire (the plan's first option, "INFO lines the server already parses"): the engine reports its Ledger over ONE
  stdout line, `INFO mem=<rows>` with rows of `owner@device:bytes` joined by commas. `owner` is one of the ledger's
  fixed owner tags (runtime/mem/include/saguaro/mem/types.hpp), `device` the engine's own word for where the bytes
  live - a device index ("0"), or "host0" / "pin0" / "unified" for ARCH 5.1's host kinds and the unified pool - and
  `bytes` the ledger's count. The whole table rides one line: every driver already folds INFO key=value pairs into
  engine.info (the batch driver's ready loop AND pump, serve/qfn_engine.py:1191 and :1405; the line driver,
  serve/server.py:1854; the shared server's _VlenLines, serve/server.py:12280), so the report needs NO driver change
  and lands whether the engine says it before READY (at load) or after; a later report replaces the table whole, so
  no row goes stale.
- `parse_report()` - {device: {owner: bytes}} in the engine's reported order; a malformed row is skipped, never an
  error (an engine's line must not break /metrics or a load); words must be label-safe (ASCII alnum + underscore,
  1..64) so no quote, brace or space can reach a metric label; a repeated row keeps the last.
- `section()` - /metrics' "mem" section (None until the engine reports); `prom_rows()` - the
  saguaro_mem_bytes{device,owner} samples (the plan's name for ARCH 13's saguaro_mem_bytes{dev,node,owner});
  `load_table_lines()` - the owner x device MiB table with a total row and "-" cells; `say_load_table()` - the one
  load print, which never ends a load (every step guarded; a broken engine prints nothing).
- An engine that says nothing - every build before the ledger's - yields None everywhere: the feature is dormant
  until the engine reports (P2 item 4 routes the allocations through the Ledger; this is item 5's side of the
  report - see open question 1).

**Step 2 (3b67653370) - the wiring, all in serve/server.py (28 lines).**

- /metrics gains the structured "mem" section next to "tiers"/"gpu_map"; the engine's facts no longer carry the
  raw report line twice (the "mem" key is filtered out of the engine section's INFO splat - the only key filtered,
  and no engine prints it today).
- /metrics/prometheus gains the ledger: one HELP/TYPE block for the name, then one sample per owner per device
  (`saguaro_mem_bytes{device="0",owner="weights"} 6678575104`); absent when the engine reports nothing, so every
  existing answer is byte-identical until then.
- QfnEngine.__init__ (serve/server.py:12350) prints the load table once per start after READY. That frame is what
  EVERY load path ends in: the first start (start_qfn), a restart after death (ensure_engine -> restart ->
  self.__init__), a context reload (_reload -> _restart_with -> restart), a mid-request restart - and the driver's
  own retry recursion completes inside one super().__init__ call, so a failed attempt prints nothing. An engine
  that reports nothing prints nothing.
- The Monitor page is untouched (OBS-1; Ken: the page stays clean) - nothing under serve/web/ changed, and no page
  code reads the new keys. The figures go to /metrics and the load line only.

**Step 3 (4745690b71) - the tests the plan names: the parse + the metric names.**

- serve/test_mem_ledger.py, 21 checks, no GPU and no real engine, on the two established patterns: the
  test_dashboard QfnStatsToMonitor pattern (the real QFN driver's _pump over fixture lines - proving the wire rides
  the existing INFO parsing and never reaches a request's stream - and a Service over a SimpleNamespace for the
  /metrics and prometheus shapes) and the test_qfn_batch_stats pattern (a fake engine script behind the real
  QfnEngine for the load print itself: the report said at load prints the table once, the figures checked; an
  engine without one loads silent).

## 2. Files

| File | State |
|---|---|
| `serve/mem_ledger.py` | new (step 1) - the wire's parse, the table, the metric rows, the load print |
| `serve/server.py` | +24/-4 (step 2) - import; /metrics "mem" section + the engine-section filter; the prometheus block; the QfnEngine load-table hook |
| `serve/test_mem_ledger.py` | new (step 3) - 21 checks |

Nothing else changed: runtime/mem, the engines, serve/qfn_engine.py and serve/web/ are untouched.

## 3. Tests run and their results (all CPU-only)

| Test | Result |
|---|---|
| `python -m unittest serve.test_mem_ledger -v` (the plan's tests: the parse + the metric names) | 21 tests, OK (1.7 s) |
| `python -m py_compile serve/server.py serve/mem_ledger.py` | clean |
| direct smoke checks (not test modules): the /metrics "mem" section + prometheus rows over a SimpleNamespace engine, the dormant path (no report -> None / no metric), say_load_table's print | as designed |

No other test module was run (the plan names none). No GPU binary was built or run; no engine; no nvidia-smi.

## 4. Rules checked (the OBS/ARCH/MEM rules this step touches)

- **OBS-1** (the web UI stays clean; diagnostics in logs and /metrics): no serve/web/ change, no page code reads the
  new keys; the figures go to /metrics ("mem" + saguaro_mem_bytes) and the one load line only.
- **OBS-3** (/metrics covers the ledger's bytes per owner per device/host/node): /metrics carries the ledger per
  owner per device now; the wire's device token already carries the host kinds and the unified pool ("host0",
  "pin0", "unified"), so host rows need no format change - they appear when the engine reports them (item 4's
  Ledger). The per-conversation and other OBS-3 series (claims, give-way, pauses, ...) are separate items.
- **OBS-4** (the load prints gain the table): the load table (owner x device, MiB, with the total) prints once per
  engine start, on every load path (first start, restart, reload).
- **ARCH 13** (Metrics: the registry lives in the engine and is exposed by the server's /metrics;
  `saguaro_mem_bytes{dev,node,owner}`; nothing new appears on the web UI): the server side exposes the metric under
  the plan's name `saguaro_mem_bytes{device,owner}` (the node label comes with the host reports - open question 3);
  the engine-side registry / report is item 4's (open question 1).
- **ARCH 5.1 / MEM-1 / MEM-2** (the Ledger is the one component; per-owner bytes are its fixed tag set's): this
  step consumes the Ledger's shape - the owner names are the fixed set of runtime/mem's types.hpp, the bytes are
  its counts - and changes none of it.
- **ARCH 2.1** (the per-owner counters are read lock-free): the report is one INFO line the engine prints at a
  quiet point (load); the server parses it off its stdout thread's facts - no new locking anywhere in serve/.
- **PLAN-migration P2 item 5** ("/metrics per owner; the load table"): delivered on the serve/ side; the engine
  side rides with item 4 (open question 1), and the P2 exit's "the load table matches per-process use" is a
  card-observable check for the manager once both land.
- **D-039** (the round-4 sign-off incl. OBS-2/5): nothing here touches event names or request ids.

## 5. GPU work left for the manager (none run here)

1. **Nothing in this step can reach a card** - it is pure Python and dormant until an engine reports. The
   card-observable checks ride with P2 item 4 (the Ledger's first data): on a real box, load QFN with the ledger
   and check (a) the load table prints once at load, (b) /metrics' "mem" section and /metrics/prometheus'
   saguaro_mem_bytes{device,owner} carry the figures, (c) the table matches per-process use (the P2 exit line),
   (d) the Monitor page is unchanged.
2. The existing GPU test suites were not touched and were not run here.

## 6. Open questions

1. **The engine side of the report (the C++ printf).** The QFN engine must (a) own a Ledger instance and (b) print
   one `INFO mem=...` line at load (the format is defined in serve/mem_ledger.py's docstring and pinned by
   serve/test_mem_ledger.py's fixtures). Neither can land in this task: item 4 (routing QFN's allocations through
   the Ledger) is not done in this branch family, so the Ledger holds nothing to report, and this box has no nvcc
   to compile-verify an engines/qfn change. The natural home is item 4's work: wherever the engine finishes its
   load (the INFO line's site in engines/qfn/src/program/generate.cpp, beside `INFO engine_kind=qfn ...`), walk the
   Ledger's table and print the rows. test_dashboard's QFN_CPP fixture checks (the printf formats vs the Python
   parsers) are the house way to pin the engine's side once it exists.
2. **How often the engine reports.** ARCH 13 ships metrics in per-second stat frames; this task wires the LOAD
   report (one line, the plan's "prints the load table once at load"). Whether the engine re-prints `INFO mem=`
   periodically or on change (the parser replaces the table whole, so any repeat is safe and stale-free) or a
   later stat frame carries it, is item 4's / a follow-up's decision.
3. **The node label.** ARCH 13's shape is saguaro_mem_bytes{dev,node,owner}; the plan's is {device,owner}, which
   is what ships. The wire already distinguishes the host kinds ("host0", "pin0") and the unified pool in its
   device token; a separate node label can join when the host reports do (parse + prom_rows grow one field).
4. **The other engines' load print.** The hook sits in QfnEngine.__init__ (serve/server.py) - P2 is QFN's. The
   line driver's StrataEngine (serve/server.py:1793) prints nothing (its engines have no ledger yet); when GLM or
   another joins, one mem_ledger.say_load_table(engine) call at the end of its start is the whole change (its INFO
   parsing already carries the report).
5. **The raw report never rides the engine's facts.** /metrics filters the "mem" key out of the engine section on
   purpose (the structured section carries it); if a tool ever wants the raw line, it is one INFO fact away in
   engine.info - say so in that tool rather than un-filtering the section.