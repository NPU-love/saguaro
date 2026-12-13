# FIX-REPORT - fixes for REVIEW-RESULT.md (port-schema-refs branch)

Scope: REVIEW-RESULT.md's findings on the diff cde67168cb..4cdffa4b (4 commits). One blocking finding, two
informational nits. Fix committed as `f272f28f3f`; this report next. No GPU, no sub-agents, relative paths only.

## Finding 1 (Blocking) - default-off test not hermetic; report's card test #2 fails -> FIXED

**What the review found**: `test_ref_and_branch_keywords_are_unsupported_by_default`
(`serve/test_responses_schema.py:78`) never pinned `serve.response_schema.SCHEMA_REFS` to False (the four enabled
siblings all `patch(..., True)`). With `SAGUARO_SCHEMA_REFS=1` set at process start, `SCHEMA_REFS` is True at import
(`serve/response_schema.py:15`), so the `$ref`/`oneOf`/`allOf` schemas compiled instead of 400ing and the module run
with the env var FAILED (4 failures) - breaking the promise in `REPORT-port-schema-refs.md:107-108` (card test #2).

**What I changed** (the review's preferred option, "the former"): wrapped the test's loop in
`with patch("serve.response_schema.SCHEMA_REFS", False):` (`serve/test_responses_schema.py:88-92`), matching the
siblings' hermeticity. The test now pins the switch-off behavior regardless of how the process was started, so both
of the report's card-test commands keep their `OK (skipped=1)` expectation and the report itself needs no edit.

**Verification** (CPU-only, the plan's one named module, one at a time, `/opt/llm/saguaro/.venv/bin/python`):

- `python -m unittest serve.test_responses_schema -v` -> `Ran 15 tests ... OK (skipped=1)` (scratch/test_off.txt)
- `SAGUARO_SCHEMA_REFS=1` same command -> `Ran 15 tests ... OK (skipped=1)` (scratch/test_on.txt) - the mode the
  review found failing now passes.

## Finding 2 (Nit, informational) - switch truthiness (`=0` the only off spelling) -> NO CHANGE

`serve/response_schema.py:15` treats any value other than `""`/`"0"` as on. The review itself notes this matches the
house pattern exactly (`serve/loop_guard.py:338`, `serve/frontend.py:362`) and requires no action. Changing it here
would make this switch the odd one out; left as-is. (Informational for the manager, as the review intended.)

## Finding 3 (Nit, informational) - `%2F` becomes a pointer separator -> NO CHANGE

`serve/response_schema.py:75` percent-decodes the whole URI fragment before splitting the JSON Pointer, so an encoded
`/` inside a definition name cannot be addressed. The review notes this mirrors Strata #9599's walk - the point of the
port - and RFC 6901's `~1` escape exists for keys containing slashes. Diverging from the upstream walk would defeat
the port's purpose; left as-is, informational only.

## GPU tests left to the manager

None added by this fix: the change is serve-side Python test code only; no engine, CUDA/HIP or GPU code path changed
(`serve/qfn_engine.py` untouched). The report's existing card-test list (`REPORT-port-schema-refs.md:73-82`, two
CPU-only unittest commands, ~10 s) stands as written, and with `f272f28f3f` both commands - including card test #2 -
now meet their stated expectation (re-verified above in both env modes).

## Hygiene

- One commit for the fix (`f272f28f3f`, only `serve/test_responses_schema.py` staged); this report force-added past
  the shared info/exclude that names FIX-REPORT.md at line 43, the house way.
- No paths outside the worktree (the two test-output files live in `scratch/`); `git add -A` never used; no `cd`, no
  stash; no hand-edit of `serve/qfn_engine.py`; no attribution trailers.
- REVIEW-RESULT.md's working-tree update (the review that replaced the previous branch's committed result) is left
  uncommitted: it is the reviewer's artifact, not a fix, and only files I changed were staged.