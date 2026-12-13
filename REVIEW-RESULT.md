# REVIEW-RESULT - port-schema-refs (diff cde67168cb..HEAD, 6 commits)

**Verdict: MERGE** - the previous review's one blocking finding (non-hermetic default-off test, card test #2 failing
under `SAGUARO_SCHEMA_REFS=1`) is fixed by `f272f28f3f` and I re-verified both of the report's card-test commands
green here in both env modes. No new findings at nit level or above; the two prior informational nits stand as
noted and were consciously left as-is by the fix.

Scope reviewed: `git diff cde67168cba1de508992100b75664a22f5af2f84..HEAD` (a33bb3d878 the port, 76d55fa5e7 the
tests, 64c6a03bc7 NOTICE, 4cdffa4b77 the REPORT, f272f28f3f the hermeticity fix, 6f11f20a08 FIX-REPORT) against
PLAN-port-schema-refs.md and REPORT-port-schema-refs.md, including the prior REVIEW-RESULT/FIX-REPORT exchange.
Read-only; no code edited. No GPU.

## Findings by severity

### Blocking / nit: none

The prior blocking finding is closed: `test_ref_and_branch_keywords_are_unsupported_by_default` now wraps its loop
in `with patch("serve.response_schema.SCHEMA_REFS", False):` (`serve/test_responses_schema.py:88-92`), matching the
four enabled siblings' hermeticity, so the test pins the switch-off behavior whether or not the env var is set at
process start. I ran both of the report's card-test commands (`REPORT-port-schema-refs.md:79-82`): env unset ->
`Ran 15 tests ... OK (skipped=1)`; `SAGUARO_SCHEMA_REFS=1` -> same. The report's promise now holds as written; no
report edit owed. (The prior review cited the card tests at `REPORT-port-schema-refs.md:107-108`; they are at
:79-82 - citation slip only, no impact.)

### Informational (unchanged from the prior review, no action owed)

- Switch truthiness: `serve/response_schema.py:15` - any value other than `""`/`"0"` turns `SAGUARO_SCHEMA_REFS`
  on; matches the house pattern exactly (`serve/loop_guard.py`, `serve/frontend.py` env switches), so `=0` is the
  only off spelling.
- `%2F` decodes to a pointer separator before the split (`serve/response_schema.py:75`), so a definition name
  containing an encoded `/` is not addressable; this mirrors Strata #9599's walk (the point of the port) and RFC
  6901's `~1` escape covers real keys with slashes. FIX-REPORT's decision to keep upstream semantics is right.
- Root-level refs (a root that is itself a `$ref`/union) still 400 with the switch on
  (`serve/response_schema.py:94-95` requires a literal `"type": "object"` root) - disclosed as the report's open
  question 1; the PR did not change that check either, and agent tool schemas have object roots.

## Checks that passed

- **Port correctness** (`serve/response_schema.py:69-89, 92-132`): `~1`-before-`~0` unescaping is the RFC 6901
  order (:76); the canonical-index guard `str(index) != part or not 0 <= index < len(target)` (:82) rejects `01`,
  `-1`, `x`, `+1` and non-ASCII digits (`int()` accepts them but `str(index)` will not match); a string target can
  never be indexed (the `isinstance(target, dict)` guard at :85 falls to the else-raise at :87-88, so no TypeError
  escape); `unquote(errors="strict")` raises `UnicodeError`, a `ValueError` subclass, so a malformed escape 400s at
  the request boundary (`ResponseValidation` -> `compile_schema`, `serve/responses.py:265`). Cycle detection via
  the per-path `seen` frozenset (:125-127) terminates on mutual recursion (each hop adds its ref) and has no
  diamond false positives - siblings inherit the parent's set unchanged (:112, :114, :120, :132) while a resolved
  ref target carries `seen | {ref}` (:127). Non-local refs 400 (:123-124); `$ref: null` slips the walk but
  `Draft202012Validator.check_schema` rejects it at :138 -> 400; `oneOf`/`allOf` non-arrays 400 (:128-131).
  Operator precedence at :96 is `(KEYWORDS | REF_KEYWORDS) if SCHEMA_REFS else KEYWORDS` - correct. Resolved
  targets are walked at depth+1 under the same 512-node/24-depth budgets, so shared/diamond structures stay
  bounded (fail-closed).
- **Feature OFF unchanged**: with the switch off, `keywords` is the old `KEYWORDS`, so `$ref`/`$defs`/`oneOf`/
  `allOf` still hit the unsupported-keyword 400 (:103-105, checked before any ref handling in the same iteration),
  and `_resolve_ref` is unreachable - no node can carry a ref keyword past the check. The only structural change
  on the off path is the extra `frozenset()` stack element, which cannot alter behavior. The pre-existing
  `test_schema_subset_rejects_refs_bad_schemas_and_unknown_keywords`
  (`serve/test_responses_schema.py:68-76`, unpatched) stays green in both modes: with the switch on its remote
  `$ref` 400s at :123-124 instead of :103-105, same status.
- **Locks/threads/stdout**: none introduced; the env var is read once at import (:15) and `compile_schema` reads
  the module global per call (so tests can patch it) - no interleaving or torn-read concern; no new lock, thread
  or output line anywhere in the diff.
- **Generated file**: `serve/qfn_engine.py` and `serve/server.py` are not in the diff (5 files: the two serve
  sources, NOTICE.md, REPORT, FIX-REPORT) - the generator rule is moot; no hand-edit concern.
- **Tests exercise the change**: the five new tests cover the PR's two cases (encoded space `#/$defs/claim%20text`,
  array-index `#/$defs/result/oneOf/0` at `serve/test_responses_schema.py:103-106`), plain refs, `oneOf`/`allOf`
  branches, a ref inside `anyOf`, validation truly running through refs (wrong type -> 500, :124-134), the cycle/
  missing/non-local/bad-index 400s (:136-159), and the complaint's own shape end-to-end - a `strict: true` tool
  whose parameters carry a local ref, completed on a conforming call and failed with no leaked deltas on a
  violating one (:161-176), mirroring the existing non-ref strict test at :55-66.
- **Frontend audit point re-confirmed**: `serve/frontend.py:1078-1099` (`may_be_string` reads `anyOf`/`oneOf`/
  `allOf`/`$ref` into `definitions`/`$defs`) - the inconsistency the plan describes is real, so the port applies.
- **`tools/check_non_linux.py`**: rc 0, 30 of 31 sources checked, 1 skipped (`engines/qfn/src/core/mtp.cpp`,
  pre-existing environmental - no llama.cpp checkout; no host sources touched) - matches the report exactly.
- **NOTICE.md credit** (diff +9 lines): names Strata PR #9599 (open), the re-implementation (no code copied), RFC
  6901, MIT License, Copyright (c) 2026 Strata contributors - house format.
- **No paths outside the repo, no secrets**: the only `/opt/...` strings in the diff are the report/FIX-REPORT
  naming the house venv interpreter; the only URL in tests is `https://example.test/schema` (a rejection case).
- **Commit hygiene**: per-part commits touch exactly their named files (f272f28f3f stages only
  `serve/test_responses_schema.py`); no Co-Authored-By/Claude-Session/Assisted-by trailers in any of the six
  commit messages; `git add -A` never used.
- **Report open questions**: all four match the code (root-level refs :94-95; `definitions` not in `REF_KEYWORDS`
  at :16; env-at-import switch; PR still open) - honest, none owed a fix here.

## GPU tests for the manager

None owed: the port is serve-side Python; no engine, CUDA/HIP or GPU code path changed and the schema is dumped
verbatim into the JSON instruction either way. The report's two card-box commands (`REPORT-port-schema-refs.md:79-82`,
CPU-only MockEngine, ~10 s) stand as written and both meet their `OK (skipped=1)` expectation on this box in both
env modes - the manager may run them as the regression gate.

## What I ran

- `/opt/llm/saguaro/.venv/bin/python -m unittest serve.test_responses_schema -v` -> `Ran 15 tests ... OK
  (skipped=1)` (2.9 s), env unset.
- `SAGUARO_SCHEMA_REFS=1` same command -> `Ran 15 tests ... OK (skipped=1)` (3.1 s).
- `/opt/llm/saguaro/.venv/bin/python tools/check_non_linux.py` -> rc 0, 30/31 checked, 1 skipped.
- Scratch: `scratch/review.diff` (the diff under review), `scratch/check_non_linux.txt` (its output).

REVIEW-RESULT.md is the only file written and committed (tracked, so no force-add needed; the shared
info/exclude entry at line 42 does not apply to tracked files); nothing else edited or committed; no GPU touched
(no CUDA/HIP binary built or run, no engine, no nvidia-smi); no sub-agents; no questions asked; relative paths
only, no cd, no git stash, no `git add -A`.