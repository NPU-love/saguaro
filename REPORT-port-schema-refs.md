# REPORT-port-schema-refs (1.3.8, shortlist-138 §3, card #9599)

Base: saguaro/q1-port-schema-refs from v1.3.7-rc7 (cde67168cb). Code-only port of Strata PR #9599
("[Engine] Resolve JSON Schema references through arrays and encoded names", Niko1221/Strata, OPEN, head 686fb40).
No GPU touched; no sub-agents; relative paths only.

## Audit (does the PR apply?)

Yes, both cited locations verified before touching anything:

- `serve/response_schema.py:6-8` - `KEYWORDS` lacks `$ref`, `$defs`, `oneOf`, `allOf`, and the walk's
  unsupported-keyword check (`:71-73` at base) therefore 400s any schema using them: the local refs,
  `$defs` containers and union branches that agent tool schemas routinely carry.
- `serve/frontend.py:1088-1096` - `may_be_string` reads `anyOf`/`oneOf`/`allOf`/`$ref` (into `definitions`/`$defs`)
  when deciding how a streaming tool argument is quoted, so the frontend already understands what
  `compile_schema` rejects - the inconsistency the plan describes. Both `json_schema` response formats
  (`ResponseValidation`, responses.py) and `strict: true` tools (response_schema.py:138-140) go through
  `compile_schema`, so valid agent schemas 400 at the request boundary.

The PR itself changes only the pointer walk inside Strata's `_only_objects` object-only check: percent-decode the
URI fragment before splitting the JSON Pointer (RFC 6901) and follow array indices as well as dictionary keys, so
`#/$defs/result/oneOf/0` and `#/$defs/claim%20text` resolve. Our tree has no `_only_objects`; the applicable part
is the pointer-resolution semantics, which now run inside `compile_schema`'s bounded walk. The object-only check
itself is Strata-specific (their service accepts union roots) and is NOT ported - see open questions.

## What changed

1. `serve/response_schema.py` (a33bb3d878, +50/-6) - behind `SAGUARO_SCHEMA_REFS` (env var, **default off**,
   read at import as a module constant so tests patch `serve.response_schema.SCHEMA_REFS`):
   - `REF_KEYWORDS = {"$ref", "$defs", "oneOf", "allOf"}` join `KEYWORDS` in the walk when the switch is on.
   - New `_resolve_ref(root, ref)`: the PR's walk - `unquote(ref[1:], errors="strict")` before the split,
     `~1`/`~0` unescaping, and on a list target a canonical in-range index (`int(part)`, `str(index) == part`,
     `0 <= index < len`) else a plain `ValueError` ("$ref does not resolve"); dict keys as before.
   - `compile_schema`'s stack now carries a per-path `seen` ref set: a `$ref` must be a string starting with `#`
     (non-local refs 400), a ref already on the path 400s ("$ref cycle"), and the resolved target is walked at
     depth+1 under the same 512-node/24-depth/keyword budgets and the `strict` object rules. `oneOf`/`allOf`
     branches are walked like `anyOf` (must be arrays).
   - Validation itself is untouched: `jsonschema`'s `Draft202012Validator` resolves `$ref` against the root at
     validation time, and the guarded validator's 1-second budget wraps the `$ref` check too.
   - Switch off (default): byte-identical behavior - the four keywords still hit the unsupported-keyword 400,
     and the new walk code is inert (no node can carry them past the keyword check).
2. `serve/test_responses_schema.py` (76d55fa5e7, +99) - five tests pinning the port (below).
3. `NOTICE.md` (64c6a03bc7, +9) - MIT credit for Strata PR #9599 (open), the walk re-implemented (no code
   copied), house format.

## Tests run (off-card, CPU-only, one module at a time)

The plan names "the touched module's tests" - `serve/test_responses_schema.py` (the module touched is
`serve/response_schema.py`; `serve/test_responses.py` is its imported harness, not run separately):

- Baseline before the change: `python -m unittest serve.test_responses_schema -v` - **10 tests, OK**
  (1 skipped: optional OpenAI SDK not installed), 1.9 s.
- After the change: same command - **15 tests, OK** (1 skipped, same), 3.0 s. The 5 new tests:
  - `test_ref_and_branch_keywords_are_unsupported_by_default` - switch off: `$ref`/`$defs`/`oneOf`/`allOf`
    schemas still 400 (default-off behavior pinned);
  - `test_refs_resolve_through_encoded_names_and_arrays_when_enabled` - the PR's two cases
    (`#/$defs/claim%20text`, `#/$defs/result/oneOf/0`) plus plain refs, `oneOf`/`allOf` branches and a ref
    inside `anyOf` all compile and accept a conforming output (200);
  - `test_ref_schemas_still_validate_the_output_when_enabled` - a wrong-typed value through a ref 500s, the
    conforming one passes (validation really runs through the resolved refs);
  - `test_unresolvable_and_cyclic_refs_are_rejected_when_enabled` - cycle, missing target, non-local ref and
    the PR's rejected index forms (past-the-end, `-1`, `x`, `01`, `2`) all 400;
  - `test_strict_tool_parameters_with_refs_are_validated` - the complaint's own shape: a `strict: true` tool
    whose parameters carry a local ref completes on a conforming call and fails (no leaked deltas) on a
    violating one, mirroring the existing non-ref strict test.
- Smoke checks (scratch, not committed): the switch off/on through `compile_schema` directly, and
  `SAGUARO_SCHEMA_REFS=1` at process start (env path works, encoded-name schema compiles).
- `python tools/check_non_linux.py` - **rc 0**: 30 of 31 sources checked, 1 skipped (pre-existing and
  environmental: engines/qfn/src/core/mtp.cpp needs a llama.cpp checkout this tree does not carry; unrelated
  to this port - no host sources touched).
- `nvcc`/`hipcc -fsyntax-only`: **N/A** - Python-only port; no C/CUDA/HIP source changed.

## Card tests for the manager (<=5 min)

None are owed: the port is serve-side Python; the engine sees the same prompt bytes as before (the schema is
dumped verbatim into the JSON instruction, refs included) and no engine/GPU code path changed. Optional
card-box regression, CPU-only (MockEngine, no GPU load), ~10 s total:

1. From the repo root: `python -m unittest serve.test_responses_schema -v` - expect `Ran 15 tests ... OK
   (skipped=1)` with `SAGUARO_SCHEMA_REFS` unset (proves the default-off path on that box's Python/jsonschema).
2. `SAGUARO_SCHEMA_REFS=1 python -m unittest serve.test_responses_schema -v` - same expectation (proves the
   on path there; jsonschema >= 4.18 assumed for Draft 2020-12, this box has 4.26.0).

## Open questions

1. **Root-level refs still 400 with the switch on.** `compile_schema` requires the schema root to literally
   carry `"type": "object"`; Strata's `_only_objects` also accepts a root that is itself a `$ref` or an
   anyOf/oneOf of object shapes. The PR did not change that check (only pointer resolution), and agent tool
   schemas have object roots, so the plan's complaint is fixed; a root-union follow-up would be a separate
   decision (it weakens our "root must be an object" invariant, which `_load` also enforces on the output).
2. **`definitions` (draft-07 style) is not in `REF_KEYWORDS`** - only `$defs`, matching the PR. `may_be_string`
   merges both; if clients send `definitions`, a follow-up can add it to the set and to `_resolve_ref`'s root.
3. **Switch granularity**: env var at import (house pattern, e.g. `SAGUARO_LOOP_GUARD_MEMO`), not a per-config
   `QFN_KEYS`-style setting and not surfaced on the Models page; turning it on is a server restart with
   `SAGUARO_SCHEMA_REFS=1`.
4. The PR is still **open** upstream (base 68d642d, head 686fb40); if it changes shape before merge, the walk
   here is self-contained enough to re-diff cheaply.

## Files and commits

- a33bb3d878 `serve/response_schema.py` - the port (default off)
- 76d55fa5e7 `serve/test_responses_schema.py` - the pinning tests
- 64c6a03bc7 `NOTICE.md` - the MIT credit
- this report, committed next (force-added past the shared info/exclude that names REPORT-*.md, the house way)

No paths outside the worktree; no secrets; no GPU; no hand-edit of serve/qfn_engine.py (untouched); scratch/
empty (no temp files needed); `git add -A` never used.