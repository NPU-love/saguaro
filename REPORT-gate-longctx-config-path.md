# REPORT - gate-longctx-config-path (1.4.0-beta.2 blocker)

The v1.4.0-beta.1 gate on mangonel AND Paul: `release_gate.py <host> v1.4.0-beta.1 --config
/opt/llm/saguaro-beta/<stem>.json` failed the long-ctx step with "no production engine config in
/opt/llm/saguaro-beta (qfn / deepseek / glm): the install is not set up for any production engine" although the
config is there. Cause (as the plan says, and confirmed in this tree): `tools/config_names.py`'s
`engine_plan(root, only=...)` compared the given `--config` value to `str(p)` / `p.name` / `p.stem` /
`bare(p.stem)` of `list_configs()`' entries, which are **bare names** - so a path never matched, the step's plan
came back empty and the step's own "no production engine config" line fired. Every step of
`PLAN-gate-longctx-config-path.md` is committed; the working tree is clean. No GPU was used: no CUDA/HIP test
binary, no engine, no `nvidia-smi`; every test below is CPU-only and runs inside `scratch/`.

## What changed

**The gate's per-engine plan reads a `--config` given as a path as the file it is** (`tools/config_names.py`).

- `engine_plan(root, only=...)` now normalises `only` before matching (`_only_path` + `_only_names`, replacing the
  inline four-way comparison):
  - a value carrying a folder (`os.sep`, Windows' `altsep` or `/`) is **the file itself**, compared resolved
    (`_same_file`): the install's own list (`list_configs(".")`, bare names), the absolute path the gate passes
    (`--config "$CFG"` from `_config_pick`), `./<config>.json` and a relative path are one config however the
    caller spelled it. A relative path is read against `root` - the folder being listed - not against the cwd
    (see Open questions).
  - **a path under another folder than root is no match**, whatever its name: a neighbouring install's
    `saguaro-<same-stem>.json` is never this install's config. (Before the fix it also did not match, by
    accident - the new test pins that it stays so, which a naive "take the stem" fix would have broken.)
  - a bare name still matches by file name, by stem or by display name, exactly as before (no behaviour change
    for `--config <stem>` / `--config saguaro-<stem>.json`); a trailing space is trimmed.
- `only_note(root, only)` (new) says **why** a named config matched nothing: the folder the file is under beside
  the folder the plan listed, or "not a config of <root>" for a path inside root that is not one (a sidecar, a
  stray json), or "no config of <root> is named <w>" for a bare name. The CLI prints it on **stderr** when
  `--engine-plan --config <x>` yields an empty plan (`NOTE engine-plan: ...`), so the gate's log carries the
  reason beside the empty plan instead of only the step's "no production engine config" line. Exit status is
  unchanged (0), so the step's own message still prints - see Open questions.
- Nothing else in the module changed: `list_configs`, `locate`, `resolve`, `matches`, `bare`, the sidecar and
  content rules, and the per-family "most recently used" plan are untouched.

The gate itself needed no change: `_step_long_ctx` already passes the config through as `$CFG`
(`tools/release_gate.py:1229-1232`), which is what made the path reach `engine_plan` in the first place.
`docs/RELEASE-CHECKS.md`'s long-ctx entry ("`--config` narrows to one") is still accurate, so no doc edit.

## Files

- `tools/config_names.py` - `_has_folder`, `_same_file`, `_only_path`, `_only_names`, `only_note` (new);
  `engine_plan` (the `only` branch through `_only_names`, docstring); the `--engine-plan` CLI block (the note on
  stderr); `import os`.
- `tools/test_config_names.py` - `EnginePlan` (5 tests) + a clause in the module docstring.
- `tools/test_release_gate.py` - `LongCtxStep.test_a_config_given_as_a_full_path_is_the_install_config`;
  module helpers `config_file()` and `engine_plan_cmd()`.
- `CHANGELOG.md` - a "Fixed:" bullet under a new `### Saguaro 1.4.0-beta.2 (prerelease)` section (see Open
  questions for the section choice).

## Plan conformance

| # | Plan item | Status |
|---|-----------|--------|
| 1 | `engine_plan`'s `only` normalised: a path -> its name/stem, compared as the file; a path under another folder than root is not a match | done (`48841726a9`) |
| 2 | ... and it says so (the reason a named config matched nothing) | done (`48841726a9`: `only_note` + the CLI's stderr `NOTE engine-plan:` line) |
| 3 | stem and bare-stem matches kept | done (`48841726a9`; pinned by the new `test_a_bare_name_a_stem_and_the_display_name` and the pre-existing `EnginePlan.test_only_narrows_to_one_config`) |
| 4 | Tests in `tools/test_config_names` (or where `engine_plan` is tested) for a full path, a bare name, a stem, a wrong folder | done (`48841726a9`: the 5 `EnginePlan` tests; `engine_plan`'s other pins live in `tools/test_release_gate.py`'s `EnginePlan`, unchanged and passing) |
| 5 | a `test_release_gate` case for the long-ctx step with `--config` as a full path | done (`f1d6998ec6`) |
| 6 | CHANGELOG line in the 1.4.0-beta section | done (`3e075510c8`, under a new 1.4.0-beta.2 section - see Open questions) |
| 7 | REPORT with "Rules checked"; no GPU | done (this file, force-added past the `REPORT-*.md` exclude) |

## Tests run and results

Run one at a time, `TMPDIR=scratch`, CPU-only, with the sanctioned venv python
(`/opt/llm/saguaro/.venv/bin/python`):

- `python -m unittest tools.test_config_names` - **28 OK** (0.09 s; 23 before, +5 new):
  - `test_a_full_path_of_the_install_is_that_config` - the beta.1 failure: `engine_plan(d, only=str(<d>/saguaro-qwen4-gate-p8.json))`
    is `[(qfn, <path>)]` (it was `[]`), with a trailing space trimmed.
  - `test_the_install_listed_by_its_own_folder` - the gate's own shape (cwd the install, `--root "."`, the config
    as the absolute path it was given, and `./<config>.json`): both find the config.
  - `test_a_bare_name_a_stem_and_the_display_name` - the file name, the stem, the display name all match; a name
    that is not there is `[]`.
  - `test_a_path_under_another_folder_is_no_match_and_is_said` - a same-named config in another folder: no match,
    this install's own plan still whole, and `only_note` says "is under <other>, not <root>"; the empty-name,
    missing-file and bare-name notes as well.
  - `test_a_sidecar_path_is_no_config` - a `<config>.conv-sessions.json` path is not a config (the module's own
    sidecar rule, for a named path), and the real config beside it still plans.
- `python -m unittest tools.test_release_gate` - **154 OK** (1.0 s; 153 before, +1 new):
  - `LongCtxStep.test_a_config_given_as_a_full_path_is_the_install_config` - the step's script still carries
    `CFG=<full path>` and `config_names.py --engine-plan --config "$CFG"`, and the plan command the script runs
    (`engine_plan_cmd`: this tree's `config_names.py`, cwd the install, `--root "."` - the install is a checkout
    of this tree) is executed for real on two temp installs: the named config plans `qfn<TAB>saguaro-qwen4-gate-p8.json`
    (the bare name the install lists it under), the same-named config of another folder plans nothing and the
    command says on stderr where the file is and where it looked, and the bare name still works.
  - The module's other 153 tests pass unchanged, among them `SyntaxOfTheGeneratedScripts` (every generated script
    is still valid bash) and `EnginePlan.test_only_narrows_to_one_config` (the pre-existing narrowing pins).

Nothing was weakened or removed: the two modules' pre-existing tests pass unedited, and no `@rule` tag, no
`spec.lock` line and no test was touched except the two additions above.

## Rules checked

Rules checked: C122 (the config name family this module owns - finding both families, the display name, writing
the new one, `resolve()` for an old path, and the sidecar/content rule: all unchanged; the change is confined to
`engine_plan`'s `only` narrowing, which now normalises a path instead of comparing strings), VER-3 (no pinned
test weakened or removed and no `@rule` tag dropped - 23 + 153 pre-existing tests pass unedited, the additions
are new), VER-4 (the GM gate holds for every production engine from P0: the long-ctx step's per-engine list is
`engine_plan`'s output, and the fix is what lets a config named with a path narrow the run to its engine
instead of failing the step), and the review conformance pieces this report carries (VER-6a's rules-checked line,
VER-6b's plan-conformance table). The rule texts live in `ref/SPEC-saguaro.md`, which is not in this worktree
(`ref/` is absent); the IDs and their pins were read from `spec.lock` and the in-tree references
(`tools/review_lint.py`, `tools/spec/trace.py`, the modules' docstrings). `spec.lock` and the `@rule` tags are
untouched.

## GPU / manager items left to the manager

Nothing here compiles or runs an engine. Left to the manager (GPU / real hosts):

- The scenario that found this bug, end to end on the two hosts: `release_gate.py mangonel v1.4.0-beta.2
  --config /opt/llm/saguaro-beta/<stem>.json` and the same on Paul - the long-ctx step's plan must now come back
  with the named engine and the step must run `tools/qwen4/long_ctx_check.py` on it (200K tokens, restart, two
  >=128K at once). This is the only check that proves the fix on the hardware that found it.
- The full v1.4.0-beta.2 gate on both hosts (the GM step per production engine, the model steps around it) - the
  fix touches only the plan the long-ctx step reads, but the release gate as a whole is the manager's.
- A host where the beta install is reached through a symlink, or where `--config` is given as a relative path
  from another cwd: `_same_file` resolves both sides, which is covered by the unit tests but not on real
  installs.

## Open questions

- **CHANGELOG section.** The plan says "CHANGELOG line in the 1.4.0-beta section". The only such section was
  `### Saguaro 1.4.0-beta.1 (prerelease)`, which is tagged `v1.4.0-beta.1` and already published, so the bullet
  went under a new `### Saguaro 1.4.0-beta.2 (prerelease)` section - the release this fix lands in - rather than
  into notes that are out. VERSION is still `1.4.0-beta.1`: bumping it is a release action and was not taken. If
  the release prefers the bullet inside the beta.1 section (a literal reading), it moves with one edit; the
  section regex `serve/test_update.py`'s version check reads (`^### Saguaro (\d+\.\d+\.\d+)`) matches either.
- **A relative `only` is read against root, not the cwd.** `engine_plan("/opt/llm/saguaro-beta",
  only="sub/x.json")` resolves to `<root>/sub/x.json`. The plan did not pin it; the alternative (the cwd) is
  meaningless for a caller that passes an absolute root, and the gate always runs with the cwd at the install
  and `--root "."`, where both readings agree.
- **The note is said, not raised.** The CLI prints `NOTE engine-plan: ...` on stderr and still exits 0, so the
  step's own "no production engine config in $BETA" line still prints above it. A hard failure (rc 1, the step
  stopping there) is a one-line change if the manager prefers the reason alone; it was left as-is to keep the
  step's exit behaviour as it is today.
- **Cross-family bare names.** `matches()` (the API/page lookup) accepts `maya-<stem>` for a `saguaro-<stem>`
  config; `engine_plan`'s bare-name matching never did (`bare(p.stem) == want` only), and this fix does not
  change that. Worth deciding separately whether the GM step's `--config` should accept the old family's bare
  name too - a config found under the old name is already handled by `locate`/`resolve` elsewhere.
- **`tools/spec/trace.py --check` cannot run in this worktree**: it exits with "SPEC file missing:
  ref/SPEC-saguaro.md" before reading anything (`ref/` is not in the tree). Pre-existing and unrelated to this
  change - no `@rule` tag was added, moved or removed - but the CI hook that runs it has not been exercised here.