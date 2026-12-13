# REPORT-port-toolcall-repair

Port of Strata PR #6315 (open)'s fix for #6285 - serve-side repair of non-strict tool-call arguments against the
declared schema. Base saguaro/q1-rel-137 (cde67168cb, v1.3.7-rc7). Code-only per the plan: no engine build, no card
owed for the port itself; the manager's agent-shaped smoke run is the field check (its arms, <=5 min a run, below).

## The failure

Our frontend parses tool calls but passes non-strict arguments through unrepaired: `MalformedToolCall`
(frontend.py:884 at the base) is parse-failure logging only, caught at :2193 (base) into `parser.malformed` for the
server's window - verified, as the shortlist's table says. A call written in a shape the tool's declared schema does
not settle - the dominant one, a parameter name missing its plural `s` (`command` for a declared, required
array-of-strings `commands`; `query` for `queries`) - reaches the client as written, and a client that validates the
arguments against the schema drops the call: one lost turn each. Their measured loss (Strata #6285, two agentic
runs): 7 refusals in 270 tool calls and 9 in 330 - ~3% of agent turns.

One shape our tree has that upstream's PR text does not spell out for us: an OpenAI or Anthropic client assembles a
call from the streamed `tool_args` deltas and never sees the final `tool_call` event's arguments (server.py:8849
OpenAI and :9060 Anthropic at the base - both drop the final event for a streamed call), so a repair that only
touched `parse_tool_call` would fix the MCP execution path and nothing a client sees. The port therefore repairs the
final parse AND the streamed view, so the streamed call is the call the final event carries.

## Source and verification

- Strata PR #6315 read with `gh pr view` / `gh pr diff` (the plan's route; copies under scratch/: strata-6315.diff,
  the PR head's frontend.py and server.py, the base's frontend.py, and the shortlist report item 8).
- Every cited file:line verified in our tree at the base first: frontend.py:884 (the `MalformedToolCall` class) and
  :2193 (the catch - logging only); response_schema.py:6-8 (the KEYWORDS vocabulary) and :71 (the unsupported-keyword
  check in `compile_schema`).
- Upstream's change: `repair_arguments(args, schema, notes)` runs where a call's arguments are final - at the end of
  `parse_tool_call`, and on the held parameters in `_close_scan` (their #5493 holds every non-string parameter until
  the call closes, so their streamed tail can be repaired there). Three slips, each only when the schema leaves one
  reading: the parameters inside one JSON object under an undeclared `arguments` (the OpenAI call shape, including
  the envelope carrying the declared array's content as plain text, a list, or JSON text within - their review
  rounds 2-3); a parameter named without its plural `s` (only when the tool declares exactly one required parameter,
  that parameter an array of strings, and the write is its name minus the `s`); an array of strings written as an
  array of objects (each object's field named the parameter's singular, or the one string field it carries).
  Anything unsettled stays exactly as written; each repair appends one note, named by their #4427 server line.

## What changed

- **serve/frontend.py** (+291/-16):
  - `repair_arguments` + its helpers at :893-1078 (`_tool_params`, `declared_type`, `_declares`, `without_plural`,
    `is_string_array`, `borrowed_parameter`, `string_items`) - upstream's rules, ported.
  - `parse_tool_call` (:1080) takes `notes`; both forms' returns (GLM's and Qwen's) go through `repair_arguments`.
  - The streamed view: `OutputParser.notes` (:1903, beside `parser.malformed`); `_reset_scan` / `_start_call` carry
    the call's schema state (`sschema`, `sprops`, `srequired`, `sset`, `sheld_name`, `sraw_pname`); `_repair_hold`
    (:2041) holds a parameter's name at its opener when the schema reads it differently (a borrowed name, an
    undeclared `arguments`); `_repaired_args` (:2057) emits the repaired parameter when its value arrives - at the
    raw arm's completion, and at `_close_scan` for a call that ended inside the value; a declared array-of-strings
    parameter's value is flattened (`string_items`) at the same point; the parse site passes `self.notes` (:2451).
    The DeepSeek / MiniMax / Inkling / ERNIE rewriters parse without the tools' schemas (:1892), so the repair is a
    no-op there by construction.
- **serve/server.py** (+10): `_say_repaired` (:7127) - Strata #4427's line under our prefix, `[saguaro] N tool call
  argument(s) repaired: ...`, once per answer, with the count riding /metrics' totals (`tool_args_repaired`); called
  at the answer's end beside `_say_malformed` (:8585).
- **serve/test_tools.py** (+152): `ArgumentRepair` (8 tests) + `RepairOverHttp` (1) - below.
- **NOTICE.md** (+16): the MIT credit, the adaptations named.

## Adaptations from the port (recorded for the manager)

1. The envelope's string values for declared non-string parameters read as JSON when they parse - this tree's
   `parse_tool_call` vocabulary - not through upstream's `coerce_value` (#5493's lenient-JSON / null-placeholder /
   Python-form-number machinery, not in this tree). A text the schema does not settle as JSON stays as written.
2. `declared_type` reads the top-level `type` (a string or a list of them), not the anyOf / oneOf branches (#2371's
   machinery): an anyOf-declared parameter is left as written - the safe direction (no repair, not a wrong one).
3. The streamed hold is per-parameter at value completion, where upstream's #5493 holds every non-string parameter
   until the call closes (their streamed shape differs from this tree's - see "The failure"). The invariant the
   tests pin: the streamed pieces add up to the final call's arguments, at whole and 1- and 3-char feeds, for every
   shape.
4. The envelope's markup check (`reject_tool_protocol`'s undeclared-field guard, `_raw_prefix`) still runs on a held
   envelope's value; a borrowed name becomes a declared parameter - the class the guard was never about.
5. `response_schema.py` is untouched, and that is the brief's "repair-then-validate": the repair consumes the same
   JSON-Schema vocabulary its KEYWORDS allows (type / properties / required / items) and runs at parse time, ahead
   of `ResponseValidation.events`' strict-function validation (response_schema.py:175-184), which now sees the
   repaired arguments - a strict call the repair settles passes validation instead of failing it. The chat path
   compiles no tool schema; the Responses API's strict path consumes the parser's output.

## No switch - the decision, for the manager to ratify

The plan: "New behaviour behind a default-off switch unless it is a pure fix." Taken as a pure fix, shipped
unconditional (upstream ships it the same way - "no default, no route, no schema"): the repair is additive - a call
the schema already settles parses and streams byte for byte as before (pinned, with and without a schema) - and only
a call whose arguments the schema would refuse is read differently; a default-off switch would leave the agent
workloads the plan names for it (Hosts: all) unrepaired by default. Reversible in one revert (the fix commit).

## Recovered-call rate on the two upstream shapes (brief item 4)

The two shapes #6285 measured - the 7/270 and 9/330 refusal runs (~2.7% of 600 calls): the repair recovers the
shapes the schema settles, and the ported tests pin 100% of the upstream PR's corpus shape classes - the issue's
four rows (the missing-plural `command`, the `arguments` object, the array of objects in both its forms) and the
review rounds' envelope shapes (the envelope's own singular slip, plain-text content, list content, JSON text within
- clean and slip-carrying), with the guards (a declared name, two required parameters, a declared `arguments`, an
ambiguous object) left exactly as written. The rate on those live runs themselves is not measured here - code-only
per the plan, no engine and no model - and is the manager's agent-shaped smoke (below); the new window line makes
the recovered count visible in the field. The repair is additive: a call that already matches is untouched.

## Tests + results (off-card, one module at a time)

- `python -m unittest serve.test_tools` - the plan's frontend test module, run once: **Ran 38 tests ... OK** (2.7 s,
  CPU-only): the 29 before (GLM's and Qwen's calls streamed and whole, quoted calls, the HTTP OpenAI/Anthropic
  paths, client stops, JSON mode, conditional-thinking tools, forced calls, the call-end rescan) plus the 9 new:
  - `ArgumentRepair`: the missing-plural-s shape at parse and streamed level (whole, 1- and 3-char feeds, streamed
    pinned to the final call); the ies plural; the arguments envelope in all five shapes; the array of objects in
    both forms; the four guards; the no-op-when-matching pin (byte-identical parse and stream, unnoted, with and
    without a schema); GLM's form; both names written (the declared write keeps); the call ended inside the held
    value (the close streams the repair's reading).
  - `RepairOverHttp`: the slip call over real HTTP - an OpenAI client's call carries the repaired arguments, and the
    run's server window showed the line live: `[saguaro] 1 tool call argument(s) repaired: a parameter named without
    its plural `s` was read as the declared one`.
- `py_compile` clean: serve/frontend.py, serve/server.py, serve/test_tools.py.
- scratch/smoke_repair.py (scratch, uncommitted): 22 checks PASS - every shape at parse and streamed level, 1-char
  feeds, GLM's form, both-names-written, no schema.
- `tools/check_non_linux.py`: rc 0, 30 of 31 checked, 1 skipped (core/mtp.cpp - no ggml checkout on this box;
  pre-existing, matches the prior runs' reports; the skip is the checker's own, not a mismatch).
- nvcc / hipcc `-fsyntax-only`: N/A - no GPU source file touched (serve/ Python only); no nvcc/hipcc on this box.

## Open questions

1. Strata PR #6315 is open. If it merges upstream, reconcile: their corpus harness vs our test class; their
   hold-everything-until-close streamed repair vs our per-parameter hold (the same invariant, different mechanism -
   this tree's streamed shape differs).
2. Duplicate-key corner: a call writing both the declared name and its borrowed slip in the reverse order (borrowed
   first) - the streamed text carries both emissions; a last-wins JSON parse agrees with the final call (the
   declared-first order is pinned: the declared write keeps, the borrowed one goes out as nothing). Pathological
   (the model writing both forms in one call); upstream's held-dict emits only the declared one.
3. Envelope-replace corner: a content/slip envelope in a multi-parameter call - the final call drops the earlier
   keys (upstream's replace semantics: the envelope's reading replaces the arguments), the streamed view keeps them
   (a client unioning the deltas sees the superset). Upstream has the same property (their `_close_scan` repairs the
   held dict only); both are valid JSON, the repaired call is recovered either way.
4. The repaired line counts the calls that parsed (the notes come from `parse_tool_call`); a repaired incomplete
   call (the stream-only repair at `_close_scan`) is not counted - upstream's shape (their `_close_scan` repair
   passes no notes either).
5. DS4.1 / MiniMax / Inkling / ERNIE tool calls are not repaired: their rewriter parsers carry no schemas
   (frontend.py:1892), as before the fix - no regression. `MinimaxRewriter` / `ErnieRewriter` take the tools in
   their ctors, so extending the repair there is a follow-up candidate if Ken's agent workloads use those models
   with array-of-strings tools.
6. No Prometheus row for the counter: upstream has `strata:tool_args_repaired_total`; our /metrics/prometheus
   serves a fixed row list, so `tool_args_repaired` rides the /metrics JSON totals and the window line. A
   one-line row if the manager wants it.
7. `coerce_value` not ported (open question 1's machinery, item 1 above): Python-form numbers (+10, 010, .5),
   null placeholders and damaged JSON inside an envelope are not read - left as written, the safe direction.

## Manager card list (the agent-shaped smoke; <=5 min a run)

No engine build and no card compute are owed for this port (serve/ Python only; the CPU tests pin every shape).
The field check, per the plan's brief item 3:

- Arm 1 (regression, ~2 min): on a card box, start the server (any engine - Qwen is Ken's agent target) and send one
  ordinary tool-call request whose arguments match the schema (curl); the call comes back byte-identical to
  pre-fix. The no-op pin is in the CPU tests; this arm confirms it on the real engine path.
- Arm 2 (field check, ~5 min): an agent-shaped run - Ken's agent harness, or a scripted multi-turn session - with a
  tool declaring an array of strings (the commands / files / queries shape); watch the server window for the
  `[saguaro] N tool call argument(s) repaired: ...` line and count the client-side refusals. A/B = the same run on
  the base (cde67168cb) vs this branch: the repaired line and the recovered calls.
- Optional: GET /metrics shows `tool_args_repaired` in the totals.

## Notes

- Commits, one per part: 4b848dd274 (the fix: serve/frontend.py, serve/server.py), c9f5770aa3 (NOTICE's credit),
  88c65ec320 (the tests), plus this report. 4 files, +453/-16 over the base.
- serve/qfn_engine.py untouched (the generated-file rule moot - nothing under engines/ changed).
- No GPU of any kind touched; no sub-agents; no questions asked; relative paths only; no cd, no git stash, no
  git add -A; scratch/ (the upstream diffs and heads, the shortlist copy, the smoke) stays untracked.
- The PLAN stays uncommitted, per the house way.