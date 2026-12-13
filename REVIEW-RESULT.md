# REVIEW-RESULT - port-toolcall-repair

**Verdict: MERGE-WITH-NITS.**

Reviewed `git diff cde67168cba1de508992100b75664a22f5af2f84..HEAD` (4 commits: 4b848dd274 the fix, c9f5770aa3 NOTICE, 88c65ec320 the tests, c7228600f3 the REPORT; 5 files, +618/-16) read-only against PLAN-port-toolcall-repair.md and REPORT-port-toolcall-repair.md. No correctness bug found. The port is sound: the repair is additive (a call the schema already settles is untouched, pinned), the streamed view is pinned to the final call at whole/1-/3-char feeds, the no-op-when-matching invariant holds with and without a schema, and the rewriter models are a no-op by construction. Findings are one policy decision for the manager to ratify and nits; nothing blocks the merge.

## What was reviewed

- `serve/frontend.py` (+291/-16): `repair_arguments` + helpers (:893-1078), `parse_tool_call`'s `notes` (:1080, both forms' returns at :1110/:1138), the streamed view's per-parameter hold (`OutputParser.notes` :1903, `_repair_hold` :2041, `_repaired_args` :2057, the scanner hold sites :2127/:2153, the raw-value completion :2235-2242, the close path :2258-2263, the parse site :2451).
- `serve/server.py` (+10): `_say_repaired` (:7127-7134), called at the answer's end beside `_say_malformed` (:8585).
- `serve/test_tools.py` (+152): `ArgumentRepair` (8 tests, :475-579) + `RepairOverHttp` (:581-608).
- `NOTICE.md` (+16): the MIT credit, the adaptations named.

## Findings

**DECISION-1 (the manager's call, not a defect): no default-off switch.** The plan: "New behaviour behind a default-off switch unless it is a pure fix." The coder shipped it unconditional, taken as a pure fix (REPORT:79-85), for the manager to ratify. The justification holds on the evidence: the repair is additive - `repair_arguments` returns `args` unchanged when the schema declares no properties or the call matches (frontend.py:976-977), a matching call parses and streams byte for byte (pinned, test_tools.py:543-560, with and without a schema), the rewriter models are a no-op by construction (frontend.py:1892, `schemas = {}`), and one revert reverses it. The plan's switch requirement is conditional ("unless it is a pure fix"); the coder's reading is defensible, but it is a policy call the plan delegates - the manager should ratify it explicitly.

**LOW-1: the tool-markup guard no longer covers a borrowed name's value.** Pre-fix, an undeclared `command` whose value carried serialized tool markup was rejected via `_raw_prefix` (frontend.py:2018-2026, called from the raw arm). Post-fix a borrowed name is held and emitted as the declared parameter with no markup check (frontend.py:2070-2073 checks `kind == "envelope"` only). Documented as adaptation 4 (REPORT:71-72), and the guard's own semantics (it guards *undeclared* fields; a borrowed name becomes a declared one) support it - but it is a real relaxation of the guard's coverage for the borrowed-name shape, and the manager should know it shipped.

**NIT-1: duplicate JSON keys in the stream when a borrowed slip is written after the declared name.** The streamed view emits the repaired borrowed value, then the declared parameter's own raw value - a JSON object with two `"commands"` keys (frontend.py:2065-2082 + 2153-2156). A last-wins client agrees with the final call (the declared-first order is pinned, test_tools.py:566-570); the reverse order is pathological (the model writing both forms in one call) and is REPORT open question 2. Upstream's held-dict emits only the declared one.

**NIT-2: streaming timing changes for an undeclared `arguments` parameter even when no repair happens.** The name is now held until its value completes (frontend.py:2051-2052, 2153), where pre-fix (with `reject_tool_protocol` off) the name streamed immediately. The concatenated stream is byte-identical (name, then value); only when the client sees the name moves. The held envelope's markup check is preserved (frontend.py:2070-2073, same message as `_raw_prefix`).

**INFO-1: envelope-branch asymmetry.** Branch 1 (all keys declared, frontend.py:1002-1015) JSON-parses a string value for a declared non-string parameter; branch 2 (slip keys, :1017-1041) does not. Safe direction (a text the schema does not settle stays as written), but the two branches read differently.

**INFO-2: an incomplete call's held value is read as raw text.** The close path (frontend.py:2258-2261) passes the value as written, so a borrowed parameter whose value is valid JSON array text streams as a one-string array carrying that text, where the parse path would have read the array. Incomplete calls are best-effort by design (pre-fix streamed the value as a plain string too); the simple case is pinned (test_tools.py:572-579).

**INFO-3: the repaired line fires only at the answer's end** (server.py:8585); a cancelled/interrupted answer neither logs nor counts its repairs - consistent (the counter counts logged repairs), but unlike `_say_malformed`, which also fires per-feed (server.py:8333).

**INFO-4: `notes.insert(0, ...)`** for the held-JSON note (frontend.py:1053-1054) is cosmetic - the window line sorts the notes anyway (server.py:7134).

## What was verified (no finding)

- **Correctness.** `repair_arguments` is conservative: each of the three slips fires only when the schema settles one reading, and the four guards (a declared name, two required parameters, a declared `arguments`, an ambiguous object) are left exactly as written (pinned, test_tools.py:527-542). The hold state machine is sequential (`sheld_name` cleared at the top of `_repaired_args`, frontend.py:2064); `sset` tracks both the written and the repaired names; the borrowed-keep rule agrees between the parse path (frontend.py:1056-1066) and the streamed path (frontend.py:2065-2069). The streamed pieces are pinned to the final call's arguments at whole/1-/3-char feeds for every shape (test_tools.py:481-491).
- **Behaviour with the feature OFF / a matching call unchanged.** No schema → no repair (frontend.py:976-977 early return); the rewriter models (DS4.1/MiniMax/Inkling/ERNIE) carry no schemas (frontend.py:1892) → no-op; a matching call parses and streams byte for byte, unnoted (pinned, test_tools.py:543-560). The scanner's shared arms are untouched on the no-hold path (`_repair_hold` returns None → the pre-fix emit, frontend.py:2127-2135/:2153-2156).
- **Locks / threads / stdout.** `_say_repaired` (server.py:7127-7134) takes `status_lock` (a non-reentrant `threading.Lock`, server.py:4193) exactly once, the `print` is outside it, and it is called only at the answer's end where no lock is held (server.py:8581-8588) - no nested acquire. One `print(..., flush=True)` per answer, the same shape as `_say_malformed`; `parser.notes` is per-request. No new thread.
- **Generated file.** `serve/qfn_engine.py` untouched; nothing under `engines/` changed (the diff is serve/ + NOTICE.md only).
- **Tests exercise the change.** `ArgumentRepair` exercises parse + streamed level at three feed sizes, the five envelope shapes, both array-of-objects forms, the four guards, the no-op pin, GLM's form, both-names-written, and the call ended inside the held value; `RepairOverHttp` drives a slip call over real HTTP and checks the OpenAI client's assembled call. Re-ran here (below) - green.
- **Cited base file:line.** Spot-checked at the base: frontend.py:884 (`MalformedToolCall`) and :2193 (the catch), response_schema.py:6-8 (KEYWORDS) / :71 / :175-184 (strict-function validation), server.py:8849/:9060 (the streamed-call final-event drop) - all correct.
- **Commits.** One per part, each naming exactly its files (fix: frontend.py+server.py; NOTICE; tests; REPORT); no Co-Authored-By / Assisted-by / Claude-Session trailers (grep clean).
- **No paths outside the repo, no secrets.** The diff touches only serve/ and NOTICE.md; no absolute paths, no credentials.

## Runs (off-card, CPU-only, one module at a time)

- `python -m unittest serve.test_tools` - **Ran 38 tests ... OK** (2.8 s) - reproduces the report's count.
- Regression modules for the touched modules (the plan's off-card "the touched module's tests"), one at a time: `serve.test_qwen4_frontend` **14 OK**, `serve.test_deepseek_tool_block` **6 OK** (the dsml rewriter's no-op path), `serve.test_qwen4_tool_markup` **8 OK** (the markup guard), `serve.test_responses_tools` **15 OK** (the Responses API's strict path consumes the parser's output). All green - the scanner's shared arms did not regress.
- `py_compile` clean: serve/frontend.py, serve/server.py, serve/test_tools.py.
- `tools/check_non_linux.py` - rc 0, 30 of 31 checked, 1 skipped (core/mtp.cpp, the checker's own pre-existing skip - matches the report).
- nvcc / hipcc `-fsyntax-only`: N/A - no GPU source file touched (serve/ Python only), as the report states.

## The manager's card list

No engine build and no card compute are owed for this port (serve/ Python only; the CPU tests pin every shape). The report's field check stands as written and complete - this review adds nothing to it:

- **Arm 1 (regression, ~2 min):** on a card box, one ordinary tool-call request whose arguments match the schema; the call comes back byte-identical to pre-fix (the no-op pin is in the CPU tests; this arm confirms it on the real engine path).
- **Arm 2 (field check, ~5 min):** an agent-shaped run with a tool declaring an array of strings; watch the server window for `[saguaro] N tool call argument(s) repaired: ...` and count client-side refusals. A/B = the same run on the base (cde67168cb) vs this branch.
- Optional: GET /metrics shows `tool_args_repaired` in the totals.

REVIEW-RESULT.md is the only file written and committed; nothing else edited or committed; no GPU touched; no sub-agents; no questions asked; relative paths only, no cd, no git stash, no git add -A; scratch files under scratch/.